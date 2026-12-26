// Local integration harness. Both the issue and the private files stay on this machine.
import { createServer } from "node:http";
import { mkdir, readdir, rm, stat, writeFile } from "node:fs/promises";
import { homedir } from "node:os";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import worker from "./src/index.js";

const day = 86400;
export async function localStore(root) {
  await mkdir(root, { mode: 0o700, recursive: true });
  const put = async (key, text, { expirationTtl }) => {
    const folder = join(root, String(expirationTtl / day), key.split("/")[0]);
    await mkdir(folder, { mode: 0o700, recursive: true });
    await writeFile(join(folder, key.split("/")[1]), text, { mode: 0o600, flag: "wx" });
  };
  async function expire(now = Date.now()) {
    for (const days of ["30", "90"]) {
      const dir = join(root, days);
      for (const id of await readdir(dir).catch(e => { if (e.code === "ENOENT") return []; throw e; })) {
        const path = join(dir, id);
        if ((await stat(path)).mtimeMs + Number(days) * day * 1000 <= now)
          await rm(path, { recursive: true, force: true });
      }
    }
  }
  return {
    expire, PRIVATE_FILES: { put },
    async LOCAL_ISSUE(issue) {
      const id = issue.body.match(/^\| Report \| ([a-f0-9-]{36}) \|$/m)[1];
      await put(id + "/issue.json", JSON.stringify(issue, null, 2), { expirationTtl: 90 * day });
      return { number: id };
    },
  };
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
  const store = await localStore(join(homedir(), ".gt4-diagnostics-local"));
  await store.expire();
  setInterval(() => store.expire().catch(() => console.error("Expiry failed")), 3600000).unref();
  createServer(async (req, res) => {
    try {
      if (!["GET", "POST"].includes(req.method) || req.headers.origin) return res.writeHead(403).end();
      const request = new Request("http://127.0.0.1:8787" + req.url, {
        method: req.method, headers: req.headers, body: req.method === "GET" ? undefined : req, duplex: "half",
      });
      const result = await worker.fetch(request, store);
      res.writeHead(result.status, Object.fromEntries(result.headers)).end(await result.text());
    } catch { res.writeHead(500).end(); }
  }).listen(8787, "127.0.0.1", () => console.log("Local only. GT4_REPORTS_URL=http://127.0.0.1:8787/v2/report"));
}
