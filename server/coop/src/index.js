// GT4 co-op code service: a room per join code, where two games find each other (docs/COOP-JOIN-CODES.md).
// A game holds a WebSocket to its room. The race goes directly from PC to PC: it never comes here, and there is no relay.
//
//   GET /v1/host?v=VERSION                 makes a room
//   GET /v1/join/CODE?v=VERSION            takes the second place (404 no such code, 409 taken, 412 another version)
//   GET /v1/back/CODE?token=TOKEN          takes its own place again after a lost connection
//
// Messages are words with spaces between. From the room:
//   room CODE TOKEN host|join STUN         the place taken
//   go KEY                                 both are here: forget the old link, find each other, with this key (hex, AES-128)
//   addr A,B,...                           the other's addresses
//   left                                   the other left for good
// From a game: addr ..., again (no link, or it is lost: a new go), bye.

const LETTERS = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // 31, no look-alikes
const CODE = /^[A-HJKMNP-Z2-9]{6}$/;
const MINUTE = 60_000;
const ALONE = 30 * MINUTE; // an unused code
const ABSENT = 10 * MINUTE; // how long a lost game's place is kept

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === "/") return new Response("ok");
    const part = url.pathname.split("/"); // "", "v1", what, code
    if (part[1] !== "v1" || request.headers.get("upgrade") !== "websocket") return new Response("not found", { status: 404 });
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
        const r = await room(code).fetch(`https://room/host?code=${code}&v=${version}`, request);
        if (r.status !== 409) return r; // (409: the code is in use)
      }
      return new Response("no free code", { status: 503 });
    }
    const code = (part[3] || "").toUpperCase();
    if (!CODE.test(code)) return new Response("no such code", { status: 404 });
    if (part[2] === "join") return room(code).fetch(`https://room/join?v=${version}`, request);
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
const other = (role) => (role === "host" ? "join" : "host");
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
    let room = await s.get("room");
    let role;
    if (what === "host") {
      if (room) return new Response("in use", { status: 409 });
      room = { code: url.searchParams.get("code"), v: url.searchParams.get("v"), host: hex(16), join: null, hostGone: 0, joinGone: 0, since: Date.now() };
      role = "host";
    } else if (!room) {
      return new Response("no such code", { status: 404 });
    } else if (what === "join") {
      if (room.join && this.socket("join")) return new Response("taken", { status: 409 }); // (one whose game crashed may come again)
      if (room.v !== url.searchParams.get("v")) return new Response("another version", { status: 412 });
      room.join = hex(16);
      role = "join";
    } else {
      const token = url.searchParams.get("token");
      role = token && token === room.host ? "host" : token && token === room.join ? "join" : null;
      if (!role) return new Response("no such place", { status: 404 });
      for (const ws of this.ctx.getWebSockets(role)) ws.serializeAttachment({ old: true }), ws.close(1000, "replaced");
    }
    room[role + "Gone"] = 0;
    await s.put("room", room);
    const pair = new WebSocketPair();
    this.ctx.acceptWebSocket(pair[1], [role]);
    pair[1].serializeAttachment({ role });
    pair[1].send(`room ${room.code} ${room[role]} ${role} ${this.env.STUN}`);
    if (what === "join") await this.go();
    await this.plan(room);
    return new Response(null, { status: 101, webSocket: pair[0] });
  }

  // its open connection (one just replaced is not)
  socket(role) {
    return this.ctx.getWebSockets(role).find((ws) => ws.readyState === 1 && !ws.deserializeAttachment()?.old);
  }
  send(role, text) {
    try {
      this.socket(role)?.send(text);
    } catch {}
  }

  async go() {
    if (!this.socket("host") || !this.socket("join")) return;
    const key = hex(16);
    this.send("host", `go ${key}`);
    this.send("join", `go ${key}`);
  }

  async webSocketMessage(ws, data) {
    const { role, old } = ws.deserializeAttachment() || {};
    if (!role || old || typeof data !== "string" || data.length > 600) return;
    const at = data.indexOf(" "), what = at < 0 ? data : data.slice(0, at), rest = at < 0 ? "" : data.slice(at + 1);
    if (what === "addr") {
      const list = rest.split(",").filter((a) => ADDR.test(a)).slice(0, 8);
      if (list.length) this.send(other(role), `addr ${list.join(",")}`);
    } else if (what === "again") {
      const last = (await this.ctx.storage.get("went")) || 0;
      if (Date.now() - last < 3000) return; // (both ask at once)
      await this.ctx.storage.put("went", Date.now());
      await this.go();
    } else if (what === "bye") {
      await this.leave(role);
      ws.close(1000, "bye");
    }
  }

  async leave(role) {
    const s = this.ctx.storage, room = await s.get("room");
    if (!room) return;
    this.send(other(role), "left");
    if (role === "host") return this.empty();
    room.join = null; // the code is good for another try
    room.joinGone = 0;
    room.since = Date.now();
    await s.put("room", room);
    await this.plan(room);
  }

  async webSocketClose(ws) {
    const { role, old } = ws.deserializeAttachment() || {};
    ws.serializeAttachment({ old: true });
    try {
      ws.close(1000); // (the closing is answered)
    } catch {}
    const room = await this.ctx.storage.get("room");
    if (!role || old || !room || !room[role]) return;
    room[role + "Gone"] = Date.now();
    await this.ctx.storage.put("room", room);
    await this.plan(room);
  }
  async webSocketError(ws) {
    await this.webSocketClose(ws);
  }

  // when the room next needs a look
  async plan(room) {
    const at = [];
    if (room.hostGone) at.push(room.hostGone + ABSENT);
    if (room.joinGone) at.push(room.joinGone + ABSENT);
    if (!room.join) at.push(room.since + ALONE);
    if (at.length) await this.ctx.storage.setAlarm(Math.min(...at) + 100);
    else await this.ctx.storage.deleteAlarm();
  }
  async alarm() {
    const room = await this.ctx.storage.get("room");
    if (!room) return;
    const now = Date.now();
    if ((room.hostGone && now >= room.hostGone + ABSENT) || (!room.join && now >= room.since + ALONE)) return this.leave("host");
    if (room.joinGone && now >= room.joinGone + ABSENT) return this.leave("join");
    await this.plan(room);
  }
  async empty() {
    for (const ws of this.ctx.getWebSockets()) ws.serializeAttachment({ old: true }), ws.close(1000, "closed");
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
  }
}
