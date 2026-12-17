// The service's answers to a session of up to six (/v2), against a local one; as room.mjs, which checks the two players' /v1.
//   node test/many.mjs [ws://127.0.0.1:8799]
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
  const { request } = await import(base.startsWith("wss") ? "node:https" : "node:http");
  const u = new URL(base.replace("ws", "http") + path);
  return new Promise((r) => {
    const q = request(u, { headers: { connection: "Upgrade", upgrade: "websocket", "sec-websocket-key": "AAAAAAAAAAAAAAAAAAAAAA==", "sec-websocket-version": "13" } });
    q.on("response", (a) => (a.resume(), r(a.statusCode)));
    q.on("upgrade", (a, s) => (s.destroy(), r(101)));
    q.on("error", (e) => r(String(e)));
    q.end();
  });
}


const host = connect("/v2/host?v=8");
const room = await host.next("room");
check("host gets a code and seat 0", room && room[3] === "host" && room[5] === "0", room);
const code = room[1], guests = [], keys = new Set();
check("an older build: 412", (await status(`/v1/join/${code}?v=8`)) === 412);
for (let i = 1; i <= 5; i++) {
  const g = connect(`/v2/join/${code}?v=8`), place = await g.next("room"), a = await host.next("go"), b = await g.next("go");
  guests[i] = { ...g, token: place[2] };
  check(`guest ${i}: a seat and a key with the host`, place[5] === String(i) && a[1] === String(i) && b[1] === "0" && a[2] === b[2] && !keys.has(a[2]), [place, a, b]);
  keys.add(a[2]);
}
check("a sixth: 409", (await status(`/v2/join/${code}?v=8`)) === 409);
guests[2].ws.send("addr 0 1.2.3.4:1000");
const heard = await host.next("addr");
check("a guest's addresses go to the host", heard?.[1] === "2" && heard[2] === "1.2.3.4:1000", heard);
guests[2].ws.send("addr 3 1.2.3.4:1000");
await host.next("addr");
host.ws.send("addr 3 5.6.7.8:9");
check("the host's to that guest", (await guests[3].next("addr"))?.slice(1).join() === "0,5.6.7.8:9");
await wait(200);
check("... and to no other", guests.every((g, i) => i === 3 || g.got.length === 0), guests.map((g) => g.got));
guests[4].ws.send("again 0");
const a4 = await host.next("go"), b4 = await guests[4].next("go");
check("again: a new key for that pair", a4?.[1] === "4" && a4[2] === b4?.[2] && !keys.has(a4[2]), [a4, b4]);
guests[1].ws.send("bye");
check("one leaves: the host is told", (await host.next("left"))?.[1] === "1");
host.ws.send("drop 5");
check("one dropped is told", !!(await guests[5].next("left")));
const late = connect(`/v2/join/${code}?v=8`);
check("the first free seat goes to the next", (await late.next("room"))?.[5] === "1");
host.ws.send("bye");
check("the host leaves: all are told", !!(await late.next("left")) && !!(await guests[3].next("left")) && !!(await guests[2].next("left")));
console.log(failed ? `${failed} failed` : "all passed");
process.exit(failed ? 1 : 0);
