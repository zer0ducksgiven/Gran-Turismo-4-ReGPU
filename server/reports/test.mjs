// Which reports get the rygar label: node test.mjs (no GitHub, no network)
import assert from "node:assert";
import { gzipSync } from "node:zlib";
import worker from "./src/index.js";

async function file(report, log) {
  const calls = [];
  globalThis.fetch = async (url, init) => {
    calls.push({ url, body: JSON.parse(init.body) });
    return new Response(JSON.stringify({ number: 1 }));
  };
  const res = await worker.fetch(
    new Request("http://localhost/v1/report", {
      method: "POST",
      headers: { "user-agent": "GT4Launcher/0.9.11" },
      body: JSON.stringify({ kind: "bug", title: "t", description: "d", version: "0.9.11", installId: "abc", ...report, log: log && gzipSync(log).toString("base64") }),
    }),
    { REPORTS_REPO: "o/r", GITHUB_TOKEN: "x" },
  );
  assert.equal(res.status, 200);
  const issue = calls.find((c) => c.url.endsWith("/issues")).body;
  return { labels: issue.labels, body: issue.body, path: calls.find((c) => c.url.includes("/contents/"))?.url };
}

const on = "[   0.0008] gt4pc 0.9.11\n[   0.9847] rygar: the used car dealer's pictures, 14\n";
const tagged = async (r, log) => (await file(r, log)).labels.includes("rygar");

let r = await file({}, on); // an older launcher: the log alone says it
assert.deepEqual(r.labels, ["bug report", "v0.9.11", "rygar"]);
assert.match(r.path, /-rygar\.log$/);
assert.match(r.body, /\| Mods on \| Rygar Edition \|/);
assert.ok(await tagged({ mods: ["rygar"] })); // no log
assert.ok(await tagged({ mods: ["rygar"] }, "[   0.0008] gt4pc 0.9.11\n"));
assert.ok(await tagged({}, on.replaceAll("\n", "\r\n")));
assert.ok(await tagged({}, "[ 1234.5000] rygar: penalty: wall (1.00, limit 2.00)\n"));

r = await file({ mods: [] }, "[   0.0008] gt4pc 0.9.11\n");
assert.deepEqual(r.labels, ["bug report", "v0.9.11"]);
assert.match(r.path, /abc-[0-9a-f]{8}\.log$/);
assert.doesNotMatch(r.body, /Mods on/);
assert.ok(!(await tagged({ description: "rygar: is great" })));
assert.ok(!(await tagged({}, "[   0.0014] settings: unknown key 'rygar'\n"))); // 0.9.10 with a newer gt4.ini
assert.ok(!(await tagged({}, '[   0.0014] rygar: rygar_off names "x", which is no feature of it\n')));
assert.ok(!(await tagged({ mods: ["made-up", 3] })));
assert.ok(!(await file({ mods: ["made-up"] })).labels.includes("made-up"));
assert.ok(!(await tagged({ mods: "rygar" })));
console.log("ok");
