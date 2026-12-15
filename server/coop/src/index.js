// GT4 co-op code service: a room per join code, where two games find each other (docs/COOP-JOIN-CODES.md).
// A game holds a WebSocket to its room; the race itself never comes here.
//
//   GET /v1/host?v=VERSION                 makes a room
//   GET /v1/join/CODE?v=VERSION            takes the second place (404 no such code, 409 taken, 412 another version)
//   GET /v1/back/CODE?token=TOKEN          takes its own place again after a lost connection
//
// Messages are words with spaces between. From the room:
//   room CODE TOKEN host|join STUN         the place taken
//   go KEY                                 both are here: forget the old link, find each other, with this key (hex, AES-128)
//   addr A,B,...                           the other's addresses
//   relay SERVER USER PASSWORD SECONDS     a relay for this game, good for so long; norelay full|off|error
//   raddr A                                the other's address at its relay
//   left                                   the other left for good
// From a game: addr ..., raddr ..., relay (no direct link, or renew), again (the link is lost: a new go), bye.

const LETTERS = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // 31, no look-alikes
const CODE = /^[A-HJKMNP-Z2-9]{6}$/;
const MINUTE = 60_000;
const ALONE = 30 * MINUTE; // an unused code
const ABSENT = 10 * MINUTE; // how long a lost game's place is kept
const RELAY_SECONDS = 12 * 3600; // (a relay stops when its credentials end)
const RELAY_TURN = 120 * MINUTE; // the month's allowance is taken for so long at a time
const RELAY_GB = 0.26; // ... what two players can use of a relay in that time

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
    await this.revoke();
    this.send("host", `go ${key}`);
    this.send("join", `go ${key}`);
  }

  async webSocketMessage(ws, data) {
    const { role, old } = ws.deserializeAttachment() || {};
    if (!role || old || typeof data !== "string" || data.length > 600) return;
    const at = data.indexOf(" "), what = at < 0 ? data : data.slice(0, at), rest = at < 0 ? "" : data.slice(at + 1);
    if (what === "addr" || what === "raddr") {
      const list = rest.split(",").filter((a) => ADDR.test(a)).slice(0, what === "addr" ? 8 : 1);
      if (list.length) this.send(other(role), `${what} ${list.join(",")}`);
    } else if (what === "again") {
      const last = (await this.ctx.storage.get("went")) || 0;
      if (Date.now() - last < 3000) return; // (both ask at once)
      await this.ctx.storage.put("went", Date.now());
      await this.go();
    } else if (what === "relay") {
      await this.relay();
    } else if (what === "bye") {
      await this.leave(role);
      ws.close(1000, "bye");
    }
  }

  // Both get one, whoever asks: each talks to its own, and the two relays to each other.
  async relay() {
    if (!this.socket("host") || !this.socket("join")) return;
    const s = this.ctx.storage;
    const last = (await s.get("relayed")) || 0;
    if (Date.now() - last < 2000) return;
    await s.put("relayed", Date.now());
    const say = (text) => (this.send("host", text), this.send("join", text));
    const env = this.env;
    if (!env.TURN_KEY_ID && !env.TEST_RELAY) return say("norelay off");
    if (!(await this.take())) return say("norelay full");
    await this.revoke();
    const users = [];
    for (const role of ["host", "join"]) {
      let got = env.TEST_RELAY ? env.TEST_RELAY.split(",") : null; // local tests: "user,password"
      if (!got) {
        try {
          const r = await fetch(`https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`, {
            method: "POST",
            headers: { Authorization: `Bearer ${env.TURN_KEY_API_TOKEN}`, "Content-Type": "application/json" },
            body: JSON.stringify({ ttl: RELAY_SECONDS }),
          });
          const ice = r.ok && (await r.json()).iceServers?.find((i) => i.username);
          if (ice) got = [ice.username, ice.credential];
          else console.log("turn", r.status);
        } catch (e) {
          console.log("turn", e.message);
        }
      }
      if (got) users.push(got[0]);
      this.send(role, got ? `relay ${env.TURN} ${got[0]} ${got[1]} ${RELAY_SECONDS}` : "norelay error");
    }
    await s.put("turn", { users, until: Date.now() + RELAY_TURN });
    await this.plan(await s.get("room"));
  }
  async take() {
    const b = this.env.BUDGET;
    const r = await b.get(b.idFromName("relay")).fetch(`https://budget/take?gb=${RELAY_GB}&of=${Number(this.env.RELAY_GB) || 0}`);
    return r.status === 200;
  }
  // the relay's credentials end with the link they were for
  async revoke() {
    const turn = await this.ctx.storage.get("turn"), env = this.env;
    if (!turn) return;
    await this.ctx.storage.delete("turn");
    if (!env.TURN_KEY_ID) return;
    for (const user of turn.users) {
      try {
        const r = await fetch(`https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/${user}/revoke`, {
          method: "POST",
          headers: { Authorization: `Bearer ${env.TURN_KEY_API_TOKEN}` },
        });
        if (!r.ok) console.log("revoke", r.status);
      } catch (e) {
        console.log("revoke", e.message);
      }
    }
  }

  async leave(role) {
    const s = this.ctx.storage, room = await s.get("room");
    if (!room) return;
    this.send(other(role), "left");
    if (role === "host") return this.empty();
    await this.revoke();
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
    const turn = await this.ctx.storage.get("turn");
    if (turn) at.push(turn.until);
    if (at.length) await this.ctx.storage.setAlarm(Math.min(...at) + 100);
    else await this.ctx.storage.deleteAlarm();
  }
  async alarm() {
    const room = await this.ctx.storage.get("room");
    if (!room) return;
    const now = Date.now();
    if ((room.hostGone && now >= room.hostGone + ABSENT) || (!room.join && now >= room.since + ALONE)) return this.leave("host");
    if (room.joinGone && now >= room.joinGone + ABSENT) return this.leave("join");
    const turn = await this.ctx.storage.get("turn");
    if (turn && now >= turn.until) {
      if (await this.take()) await this.ctx.storage.put("turn", { ...turn, until: now + RELAY_TURN });
      else await this.revoke(), this.send("host", "norelay full"), this.send("join", "norelay full");
    }
    await this.plan(room);
  }
  async empty() {
    await this.revoke();
    for (const ws of this.ctx.getWebSockets()) ws.serializeAttachment({ old: true }), ws.close(1000, "closed");
    await this.ctx.storage.deleteAlarm();
    await this.ctx.storage.deleteAll();
  }
}

// What the relays may still carry this month
export class Budget {
  constructor(ctx) {
    this.ctx = ctx;
  }
  async fetch(request) {
    const url = new URL(request.url), month = new Date().toISOString().slice(0, 7);
    let used = (await this.ctx.storage.get("used")) || { month, gb: 0 };
    if (used.month !== month) used = { month, gb: 0 };
    const gb = Number(url.searchParams.get("gb"));
    if (used.gb + gb > Number(url.searchParams.get("of"))) return new Response("full", { status: 403 });
    used.gb += gb;
    await this.ctx.storage.put("used", used);
    return new Response("ok");
  }
}
