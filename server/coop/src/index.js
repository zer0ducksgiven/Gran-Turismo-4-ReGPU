// GT4 co-op code service: a room per join code, where two games find each other (docs/COOP-JOIN-CODES.md).
// A game holds a WebSocket to its room. The race goes directly from PC to PC: it never comes here, and there is no relay.
//
//   GET /v2/host?v=VERSION                 makes a room
//   GET /v2/join/CODE?v=VERSION            takes a place (404 no such code, 409 full, 412 another version)
//   GET /v2/back/CODE?token=TOKEN          takes its own place again after a lost connection
//
// The host has seat 0 and up to five guests seats 1 to 5. Each guest is linked to the host alone, with a key of their
// own; the guests never hear each other's addresses. Messages are words with spaces between. From the room:
//   room CODE TOKEN host|join STUN SEAT    the place taken
//   go SEAT KEY                            find that one (a guest's is always 0, the host): forget the old link, with this key (hex, AES-128)
//   addr SEAT A,B,...                      their addresses
//   left SEAT                              they left for good
// From a game: addr SEAT ..., again SEAT (no link, or it is lost: a new go), drop SEAT (the host: that place is free), bye.
//
// /v1/... is the same for two players, without the seats in the messages: the test builds up to 6 speak it.

const LETTERS = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // 31, no look-alikes
const CODE = /^[A-HJKMNP-Z2-9]{6}$/;
const MINUTE = 60_000;
const ALONE = 30 * MINUTE; // an unused code
const GUESTS = 5;
const ABSENT = 10 * MINUTE; // how long a lost game's place is kept

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === "/") return new Response("ok");
    const part = url.pathname.split("/"); // "", "v1", what, code
    const multi = part[1] === "v2";
    if ((part[1] !== "v1" && !multi) || request.headers.get("upgrade") !== "websocket") return new Response("not found", { status: 404 });
    const version = url.searchParams.get("v") || "";
    if (part[2] !== "back" && !/^[\w.-]{1,24}$/.test(version)) return new Response("no version", { status: 400 });

    if (env.LIMITER) {
      const { success } = await env.LIMITER.limit({ key: request.headers.get("cf-connecting-ip") || "local" });
      if (!success) return new Response("too many tries", { status: 429 });
    }
    const room = (code) => env.ROOMS.get(env.ROOMS.idFromName(code));
    if (part[2] === "host") {
      for (let i = 0; i < 5; i++) {
        const code = env.TEST_CODE || randomCode();
        const r = await room(code).fetch(`https://room/host?code=${code}&v=${version}&max=${multi ? GUESTS : 1}`, request);
        if (r.status !== 409) return r; // (409: the code is in use)
      }
      return new Response("no free code", { status: 503 });
    }
    const code = (part[3] || "").toUpperCase();
    if (!CODE.test(code)) return new Response("no such code", { status: 404 });
    if (part[2] === "join") return room(code).fetch(`https://room/join?v=${version}&max=${multi ? GUESTS : 1}`, request);
    if (part[2] === "back") return room(code).fetch(`https://room/back?token=${encodeURIComponent(url.searchParams.get("token") || "")}`, request);
    return new Response("not found", { status: 404 });
  },
};

function randomCode() {
  let s = "";
  while (s.length < 6) {
    const b = crypto.getRandomValues(new Uint8Array(1))[0];
    if (b < 248) s += LETTERS[b % 31]; // (248 = 8 * 31: every letter as likely)
  }
  return s;
}
const hex = (n) => [...crypto.getRandomValues(new Uint8Array(n))].map((b) => b.toString(16).padStart(2, "0")).join("");
// up to eight "1.2.3.4:5" or "[::1]:5"
const ADDR = /^(\d{1,3}(\.\d{1,3}){3}|\[[0-9a-fA-F:]{2,39}\]):\d{1,5}$/;

export class Room {
  constructor(ctx, env) {
    this.ctx = ctx;
    this.env = env;
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
  }

  async fetch(request) {
    const url = new URL(request.url), what = url.pathname.slice(1);
    const s = this.ctx.storage;
    let room = await s.get("room"), seat;
    if (what === "host") {
      if (room) return new Response("in use", { status: 409 });
      room = { code: url.searchParams.get("code"), v: url.searchParams.get("v"), max: Number(url.searchParams.get("max")), seats: { 0: { token: hex(16), gone: 0 } }, since: Date.now() };
      seat = 0;
    } else if (!room) {
      return new Response("no such code", { status: 404 });
    } else if (what === "join") {
      if (room.v !== url.searchParams.get("v") || room.max !== Number(url.searchParams.get("max"))) return new Response("another version", { status: 412 });
      const all = Array.from({ length: room.max }, (_, i) => i + 1);
      seat = all.find((i) => !room.seats[i]) ?? all.find((i) => !this.socket(i)); // (the place of one whose game crashed, if it must be)
      if (!seat) return new Response("full", { status: 409 });
      room.seats[seat] = { token: hex(16), gone: 0 };
    } else {
      const token = url.searchParams.get("token");
      seat = Object.keys(room.seats).map(Number).find((i) => token && room.seats[i].token === token);
      if (seat === undefined) return new Response("no such place", { status: 404 });
      for (const ws of this.ctx.getWebSockets(`s${seat}`)) ws.serializeAttachment({ old: true }), ws.close(1000, "replaced");
      room.seats[seat].gone = 0;
    }
    await s.put("room", room);
    const pair = new WebSocketPair();
    this.ctx.acceptWebSocket(pair[1], [`s${seat}`]);
    pair[1].serializeAttachment({ seat });
    pair[1].send(`room ${room.code} ${room.seats[seat].token} ${seat ? "join" : "host"} ${this.env.STUN}${room.max > 1 ? ` ${seat}` : ""}`);
    if (what === "join") this.go(room, seat);
    await this.plan(room);
    return new Response(null, { status: 101, webSocket: pair[0] });
  }

  // its open connection (one just replaced is not)
  socket(seat) {
    return this.ctx.getWebSockets(`s${seat}`).find((ws) => ws.readyState === 1 && !ws.deserializeAttachment()?.old);
  }
  // a message about the player in seat `about`
  send(room, seat, word, about, rest = "") {
    try {
      this.socket(seat)?.send([word, ...(room.max > 1 ? [about] : []), ...(rest ? [rest] : [])].join(" "));
    } catch {}
  }

  go(room, guest) {
    if (!this.socket(0) || !this.socket(guest)) return;
    const key = hex(16);
    this.send(room, 0, "go", guest, key);
    this.send(room, guest, "go", 0, key);
  }

  async webSocketMessage(ws, data) {
    const { seat, old } = ws.deserializeAttachment() || {};
    if (seat === undefined || old || typeof data !== "string" || data.length > 600) return;
    const s = this.ctx.storage, room = await s.get("room");
    if (!room) return;
    const w = data.split(" "), what = w.shift();
    const said = room.max > 1 && what !== "bye" ? Number(w.shift()) : 1;
    if (seat === 0 && what !== "bye" && !(said >= 1 && room.seats[said])) return;
    const to = seat === 0 ? said : 0, guest = seat || said; // (the host and one guest)
    if (what === "addr") {
      const list = (w[0] || "").split(",").filter((a) => ADDR.test(a)).slice(0, 8);
      if (list.length) this.send(room, to, "addr", seat, list.join(","));
    } else if (what === "again") {
      const last = (await s.get(`went${guest}`)) || 0;
      if (Date.now() - last < 3000) return; // (both ask at once)
      await s.put(`went${guest}`, Date.now());
      this.go(room, guest);
    } else if (what === "drop" && seat === 0) {
      this.send(room, guest, "left", 0);
      const gone = this.socket(guest);
      gone?.serializeAttachment({ old: true }), gone?.close(1000, "dropped");
      await this.free(room, guest);
    } else if (what === "bye") {
      await this.leave(room, seat);
      ws.close(1000, "bye");
    }
  }

  async leave(room, seat) {
    if (seat === 0) {
      for (const i in room.seats) if (i !== "0") this.send(room, i, "left", 0);
      return this.empty();
    }
    this.send(room, 0, "left", seat);
    await this.free(room, seat);
  }
  async free(room, seat) { // the code is good for another try
    delete room.seats[seat];
    room.since = Date.now();
    await this.ctx.storage.put("room", room);
    await this.plan(room);
  }

  async webSocketClose(ws) {
    const { seat, old } = ws.deserializeAttachment() || {};
    ws.serializeAttachment({ old: true });
    try {
      ws.close(1000); // (the closing is answered)
    } catch {}
    const room = await this.ctx.storage.get("room");
    if (seat === undefined || old || !room || !room.seats[seat]) return;
    room.seats[seat].gone = Date.now();
    await this.ctx.storage.put("room", room);
    await this.plan(room);
  }
  async webSocketError(ws) {
    await this.webSocketClose(ws);
  }

  // when the room next needs a look
  async plan(room) {
    const at = Object.values(room.seats).filter((p) => p.gone).map((p) => p.gone + ABSENT);
    if (Object.keys(room.seats).length < 2) at.push(room.since + ALONE);
    if (at.length) await this.ctx.storage.setAlarm(Math.min(...at) + 100);
    else await this.ctx.storage.deleteAlarm();
  }
  async alarm() {
    const room = await this.ctx.storage.get("room");
    if (!room) return;
    const now = Date.now(), late = (i) => room.seats[i]?.gone && now >= room.seats[i].gone + ABSENT;
    if (late(0) || (Object.keys(room.seats).length < 2 && now >= room.since + ALONE)) return this.leave(room, 0);
    for (let i = 1; i <= room.max; i++) if (late(i)) await this.leave(room, i);
    if (Object.keys(room.seats).length) await this.plan(room);
  }
  async empty() {
    for (const ws of this.ctx.getWebSockets()) ws.serializeAttachment({ old: true }), ws.close(1000, "closed");
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
  }
}
