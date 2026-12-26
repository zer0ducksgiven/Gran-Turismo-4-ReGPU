// The Worker authenticates the batch request. Object transfers use only the
// short-lived headers returned for that object, never the API credential.
export function configured(env) {
  return !!(env.GITHUB_TOKEN && env.REPORTS_REPO && env.LFS_USER);
}

export async function upload(env, files) {
  const type = "application/vnd.git-lfs+json";
  const objects = new Map(files.map(f => [f.sha256, f.bytes]));
  const res = await fetch(`https://github.com/${env.REPORTS_REPO}.git/info/lfs/objects/batch`, {
    method: "POST", redirect: "error",
    headers: { authorization: "Basic " + btoa(env.LFS_USER + ":" + env.GITHUB_TOKEN),
      accept: type, "content-type": type, "user-agent": "GT4Launcher" },
    body: JSON.stringify({ operation: "upload", transfers: ["basic"],
      objects: [...objects].map(([oid, bytes]) => ({ oid, size: bytes.length })) }),
  });
  if (!res.ok) throw Error("LFS batch failed");
  const batch = await res.json();
  if (batch.transfer && batch.transfer !== "basic") throw Error("Unsupported transfer");
  for (const { oid, size, error, actions } of batch.objects) {
    const bytes = objects.get(oid);
    if (error || !bytes || bytes.length !== size) throw Error("Invalid LFS object");
    objects.delete(oid);
    // No actions means the object already exists.
    if (!actions) continue;
    for (const op of ["upload", "verify"]) {
      const action = actions[op];
      if (!action && op === "verify") continue;
      if (new URL(action.href).protocol !== "https:") throw Error("Invalid transfer URL");
      const verify = op === "verify";
      const result = await fetch(action.href, {
        method: verify ? "POST" : "PUT", redirect: "error",
        headers: { "content-type": verify ? type : "application/octet-stream", ...action.header },
        body: verify ? JSON.stringify({ oid, size }) : bytes,
      });
      if (!result.ok) throw Error("LFS transfer failed");
    }
  }
  if (objects.size) throw Error("Missing LFS object");
}

// Publish pointers together. If another report wins the race, rebuild on
// its tree. Never force-update the branch or put the file bytes in Git.
export async function publish(gh, branch, number, files) {
  const folder = `reports/${number}/`;
  const entry = (name, content) => ({ path: folder + name, type: "blob", mode: "100644", content });
  const tree = files.map(f => entry(f.name,
    `version https://git-lfs.github.com/spec/v1\noid sha256:${f.sha256}\nsize ${f.bytes.length}\n`));
  tree.push(entry(".gitattributes", "* filter=lfs diff=lfs merge=lfs -text\n.gitattributes -filter -diff -merge text\n"));
  for (let attempt = 0; ; attempt++) {
    const head = await gh("/commits/" + encodeURIComponent(branch), "GET");
    const next = await gh("/git/trees", "POST", { base_tree: head.commit.tree.sha, tree });
    const commit = await gh("/git/commits", "POST", {
      message: "Add diagnostics for report " + number, parents: [head.sha], tree: next.sha,
    });
    try {
      await gh("/git/refs/heads/" + branch, "PATCH", { sha: commit.sha, force: false });
      return commit.sha;
    } catch (e) {
      if (attempt >= 2 || ![409, 422].includes(e.status)) throw e;
    }
  }
}
