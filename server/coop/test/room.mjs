// The service's answers, against a local one:  npx wrangler dev --port 8799 --var TEST_RELAY:user,pass --var RELAY_GB:0.3
//   node test/room.mjs [ws://127.0.0.1:8799]
// (The eleventh try in a minute is refused: wait a minute between runs.)
const base = process.argv[2] || "ws://127.0.0.1:8799";
let failed = 0;
const check = (what, ok, saw) => (ok || failed++, console.log(ok ? "ok  " : "FAIL", what, ok ? "" : saw));
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

function connect(path) {
  const ws = new WebSocket(base + path), got = [];
  const c = { ws, got, closed: false };
  c.opened = new Promise((r) => ((ws.onopen = () => r(true)), (ws.onerror = () => r(false))));
  ws.onmessage = (m) => got.push(m.data);
  ws.onclose = () => (c.closed = true);
  c.next = async (word) => {
    for (let i = 0; i < 300; i++, await wait(10)) {
      const k = got.findIndex((m) => m.split(" ")[0] === word);
      if (k >= 0) return got.splice(k, 1)[0].split(" ");
    }
    return null;
  };
  return c;
}
async function status(path) { // of a refused upgrade
  const { request } = await import("node:http");
  const u = new URL(base.replace("ws", "http") + path);
  return new Promise((r) => {
    const q = request(u, { headers: { connection: "Upgrade", upgrade: "websocket", "sec-websocket-key": "AAAAAAAAAAAAAAAAAAAAAA==", "sec-websocket-version": "13" } });
    q.on("response", (a) => (a.resume(), r(a.statusCode)));
    q.on("upgrade", (a, s) => (s.destroy(), r(101)));
    q.on("error", (e) => r(String(e)));
    q.end();
  });
}

const host = connect("/v1/host?v=5");
const room = await host.next("room");
check("host gets a code", room && /^[A-HJKMNP-Z2-9]{6}$/.test(room[1]) && room[3] === "host", room);
const code = room[1];
check("no such code: 404", (await status("/v1/join/AAAAAA?v=5")) === 404);
check("a code with a look-alike: 404", (await status("/v1/join/AAAA0O?v=5")) === 404);
check("another version: 412", (await status(`/v1/join/${code}?v=4`)) === 412);
const join = connect(`/v1/join/${code.toLowerCase()}?v=5`);
const place = await join.next("room");
const a = await host.next("go"), b = await join.next("go");
check("both get the same key", a && b && a[1] === b[1] && /^[0-9a-f]{32}$/.test(a[1]), [a, b]);
check("a third: 409", (await status(`/v1/join/${code}?v=5`)) === 409);
host.ws.send("addr 192.168.1.5:1000,[2001:db8::1]:1000,evil,1.2.3.4:1000");
const addr = await join.next("addr");
check("addresses pass, nonsense does not", addr && addr[1] === "192.168.1.5:1000,[2001:db8::1]:1000,1.2.3.4:1000", addr);
join.ws.send("relay");
const ra = await host.next("relay"), rb = await join.next("relay");
check("both get a relay", ra && rb && ra[2] === "user" && ra[4] === "43200", [ra, rb]);
await wait(2100);
host.ws.send("relay");
const full = await join.next("norelay");
check("the month's allowance is kept to", full && full[1] === "full", full);
join.ws.close();
await wait(300);
const back = connect(`/v1/back/${code}?token=${place[2]}`);
check("its place again", (await back.next("room"))?.[3] === "join");
back.ws.send("again");
const a2 = await host.next("go"), b2 = await back.next("go");
check("again: a new key for both", a2 && b2 && a2[1] === b2[1] && a2[1] !== a[1], [a2, b2]);
back.ws.send("bye");
check("the other is told", !!(await host.next("left")));
const crashed = connect(`/v1/join/${code}?v=5`);
await crashed.next("go");
crashed.ws.close(); // (no bye)
await wait(300);
const second = connect(`/v1/join/${code}?v=5`);
check("the code takes another, also after one that never said bye", !!(await second.next("go")));
host.ws.send("bye");
check("the host leaves: told", !!(await second.next("left")));
for (let i = 0; i < 300 && second.ws.readyState < 2; i++) await wait(10);
check("... and the room is gone", second.ws.readyState >= 2);
const last = await status(`/v1/join/${code}?v=5`);
check("... its code too", last === 404 || last === 429, last);
let limited = false;
for (let i = 0; i < 12 && !limited; i++) limited = (await status("/v1/join/AAAAAA?v=5")) === 429;
check("too many tries: 429", limited);
console.log(failed ? `${failed} failed` : "all passed");
process.exit(failed ? 1 : 0);
