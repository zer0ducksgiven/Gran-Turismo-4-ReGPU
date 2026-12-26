// Which reports get the rygar label: node test.mjs (no GitHub, no network)
import assert from "node:assert";
import { gzipSync } from "node:zlib";
import worker from "./src/index.js";

async function file(report, log) {
  const calls = [], files = [];
  globalThis.fetch = async (url, init) => {
    calls.push({ url, body: init.body && JSON.parse(init.body) });
    return new Response(JSON.stringify({ number: 1, private: true }));
  };
  const res = await worker.fetch(
    new Request("http://localhost/v1/report", {
      method: "POST",
      headers: { "user-agent": "GT4Launcher/0.9.11" },
      body: JSON.stringify({ kind: "bug", title: "t", description: "d", version: "0.9.11", installId: "abc", ...report, log: log && gzipSync(log).toString("base64") }),
    }),
    { PRIVATE_FILES: { put: async key => files.push(key) }, REPORTS_REPO: "o/r", GITHUB_TOKEN: "x" },
  );
  assert.equal(res.status, 200);
  const issue = calls.find((c) => c.url.endsWith("/issues")).body;
  return { labels: issue.labels, body: issue.body, path: files[0] };
}

const on = "[   0.0008] gt4pc 0.9.11\n[   0.9847] rygar: the used car dealer's pictures, 14\n";
const tagged = async (r, log) => (await file(r, log)).labels.includes("rygar");

let r = await file({}, on); // an older launcher: the log alone says it
assert.deepEqual(r.labels, ["bug report", "v0.9.11", "rygar"]);
assert.equal(r.path, undefined);
assert.match(r.body, /\| Mods on \| Rygar Edition \|/);
assert.ok(await tagged({ mods: ["rygar"] })); // no log
assert.ok(await tagged({ mods: ["rygar"] }, "[   0.0008] gt4pc 0.9.11\n"));
assert.ok(await tagged({}, on.replaceAll("\n", "\r\n")));
assert.ok(await tagged({}, "[ 1234.5000] rygar: penalty: wall (1.00, limit 2.00)\n"));

r = await file({ mods: [] }, "[   0.0008] gt4pc 0.9.11\n");
assert.deepEqual(r.labels, ["bug report", "v0.9.11"]);
assert.doesNotMatch(r.body, /Install|abc-/);
assert.doesNotMatch(r.body, /Mods on/);
assert.ok(!(await tagged({ description: "rygar: is great" })));
assert.ok(!(await tagged({}, "[   0.0014] settings: unknown key 'rygar'\n"))); // 0.9.10 with a newer gt4.ini
assert.ok(!(await tagged({}, '[   0.0014] rygar: rygar_off names "x", which is no feature of it\n')));
assert.ok(!(await tagged({ mods: ["made-up", 3] })));
assert.ok(!(await file({ mods: ["made-up"] })).labels.includes("made-up"));
assert.ok(!(await tagged({ mods: "rygar" })));

import { localStore } from "./local.mjs";
import { mkdtemp, readFile, readdir, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

const root = await mkdtemp(join(tmpdir(), "report-"));
const store = await localStore(root);
const doc = { schema: 2, runtime: { rygar_active: "1", ztune_active: "1", specii_files: "100" },
  settings: { physics_hz: 60 }, events: ["event", "0.001  mode: menu"], contact: "secret", performance: [], stack: [] };
const send = (payload, env = store) => worker.fetch(new Request("http://localhost/v2/report", {
  method: "POST", headers: { "user-agent": "GT4Launcher/1" },
  body: JSON.stringify({ kind: "bug", title: "Test", description: "Test", ...payload }),
}), env);
try {
  const probe = new Request("http://localhost/v2/report");
  assert.equal((await worker.fetch(probe, {})).headers.has("GT4-Private-Files"), false);
  assert.equal((await worker.fetch(probe, store)).headers.get("GT4-Private-Files"), "2");
  const log = gzipSync(JSON.stringify(doc)).toString("base64");
  assert.equal((await send({ log }, {})).status, 503);
  assert.equal((await send({ log: "broken" })).status, 400);
  const response = await send({ log, installId: "secret", contact: "private@example.test" });
  assert.equal(response.status, 200);
  const id = (await response.json()).id.slice(1);
  const read = async (days, name) => JSON.parse(await readFile(join(root, days, id, name + ".json")));
  const issue = await read("90", "issue");
  assert.doesNotMatch(issue.body, /secret|Install|event\b/);
  assert.deepEqual(issue.labels.slice(2), ["rygar", "ztune", "specii"]);
  assert.deepEqual((await read("90", "events")).events, ["0.001  mode: menu"]);
  assert.match(issue.body, /private@example/);
  assert.equal((await read("90", "diagnostics")).contact, undefined);
  assert.equal((await read("90", "diagnostics")).events, undefined);
  await store.expire(Date.now() + 31 * 86400000);

  assert.equal((await read("90", "diagnostics")).schema, 2);
  await store.expire(Date.now() + 91 * 86400000);
  assert.deepEqual(await readdir(join(root, "90")), []);
  const failed = await send({ log }, { ...store, LOCAL_ISSUE: async () => { throw Error("failed"); } });
  assert.equal(failed.status, 502);
  for (const days of ["90"])
    for (const dir of await readdir(join(root, days))) assert.deepEqual(await readdir(join(root, days, dir)), []);
  assert.equal((await send({})).status, 200);
} finally { await rm(root, { recursive: true, force: true }); }

import { parts } from "./src/parts.js";
const original = "abc🏁\r\n" + "é".repeat(12);
const split = [...parts("events.json", original, 5)];
assert.equal(split[0].name, "events.json.part0001");
assert.ok(split.every(p => p.bytes.length <= 5));
assert.equal(split.map(p => new TextDecoder("utf-8", { fatal: true }).decode(p.bytes)).join(""), original);
assert.equal([...parts("events.json", "12345", 5)][0].name, "events.json");

import { bundle, sanitize } from "./src/bundle.js";
import { createHash } from "node:crypto";
const sha = data => createHash("sha256").update(data).digest("hex");
const chunks = await bundle(sanitize(doc), 16);
const manifest = JSON.parse(new TextDecoder().decode(chunks.at(-1).bytes));
for (const file of manifest.files) {
  assert.ok(file.parts.length > 1);
  const bytes = Buffer.concat(file.parts.map(p => chunks.find(c => c.name === p.name).bytes));
  assert.equal(sha(bytes), file.sha256);
  assert.equal(bytes.length, file.size);
}

// Run both protocols against in-memory endpoints. No external requests.
const production = { GITHUB_TOKEN: "test", REPORTS_REPO: "o/r", LFS_USER: "sender" };
const objects = new Map(), verified = [], issues = [];
let privateRepo = true, incomplete = false, heads = 0, tree, linked;
globalThis.fetch = async (input, init) => {
  const url = new URL(input);
  const path = url.pathname.replace(/^\/repos\/o\/r/, "");
  const data = typeof init.body === "string" ? JSON.parse(init.body) : undefined;
  if (url.hostname === "objects.test") {
    assert.equal(init.headers.authorization, "temporary");
    if (init.method === "PUT") {
      assert.equal(path, "/" + sha(init.body));
      objects.set(sha(init.body), init.body);
    } else verified.push(data.oid);
    return new Response(null);
  }
  if (path.endsWith("/objects/batch")) {
    assert.equal(data.operation, "upload");
    assert.equal(init.headers.authorization, "Basic " + btoa("sender:test"));
    return Response.json({ objects: incomplete ? [] : data.objects.map(obj => {
      const action = { href: "https://objects.test/" + obj.oid, header: { authorization: "temporary" } };
      return { ...obj, actions: { upload: action, verify: action } };
    }) });
  }
  if (!path) return Response.json({ private: privateRepo, default_branch: "main" });
  if (path === "/issues") {
    issues.push(data);
    return Response.json({ number: 42 });
  }
  if (path === "/commits/main") return Response.json({ sha: "parent", commit: { tree: { sha: "base" + ++heads } } });
  if (path === "/git/trees") {
    assert.equal(data.base_tree, "base" + heads);
    tree = data.tree;
    return Response.json({ sha: "tree" });
  }
  if (path === "/git/commits") return Response.json({ sha: "commit" });
  if (path === "/git/refs/heads/main") {
    assert.equal(data.force, false);
    return Response.json({}, { status: heads === 1 ? 422 : 200 });
  }
  if (path === "/issues/42") {
    linked = data.body;
    return Response.json({});
  }
  throw Error("Unexpected request");
};
const payload = { contact: "private@example.test", description: "player text",
  log: gzipSync(JSON.stringify({ ...doc, stack: ["secret", "gt4pc.exe+AF"],
    race: { course: "/home/secret" }, runtime: { mods: "secret" }, settings: { physics_hz: 60, secret: 5 } })).toString("base64") };
assert.equal((await send(payload, production)).status, 200);
assert.equal(heads, 2);
assert.equal(objects.size, 3);
assert.deepEqual(verified, [...objects.keys()]);
assert.match(linked, /private@example.test/);
assert.match(linked, /player text/);
assert.doesNotMatch(linked, /pending/);
for (const entry of tree) {
  assert.ok(entry.path.startsWith("reports/42/"));
  if (entry.path.endsWith(".gitattributes")) continue;
  const [, oid, size] = entry.content.match(/oid sha256:([a-f0-9]{64})\nsize (\d+)/);
  assert.equal(objects.get(oid).length, Number(size));
  assert.doesNotMatch(new TextDecoder().decode(objects.get(oid)), /secret|private@example|player text/);
  assert.ok(linked.includes("/blob/commit/" + entry.path));
}
incomplete = true;
const failed = await send(payload, production);
assert.equal(failed.status, 502);
assert.match((await failed.json()).error, /#42/);
assert.match(issues.at(-1).body, /pending/);
privateRepo = false;
assert.equal((await send(payload, production)).status, 503);
assert.equal(issues.length, 2);
