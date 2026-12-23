# GT4 reports server

A Cloudflare Worker that receives the launcher's bug reports (Report tab) and files each as an issue in a
private GitHub repo. The attached gt4.log is stored as a file in the same repo and linked from the issue.

    POST /v1/report  { kind: "bug", title, description, contact?, version, installId, system, mods?, log? }

`log` is gzip, base64. Only requests with a `GT4Launcher/` user agent are accepted, 10 per minute per address.

Reports from a game with Rygar Edition on get the `rygar` label and a `-rygar.log` name, so its author can find them
(`is:issue label:rygar`) and the others can be read without them (`-label:rygar`). The launcher says so in `mods`; for
older launchers the Worker looks for the game's own `rygar:` lines in the log. `node test.mjs` checks this.

## Deploy

1. Create the private repo `zer0ducksgiven/gt4-reports` (with a commit on `main`, e.g. a README: the Contents API needs a branch).
2. Create a fine-grained personal access token limited to that repo only, with Contents and Issues read/write.
3. From this folder:

       npm install
       npx wrangler secret put GITHUB_TOKEN     # paste the token
       npx wrangler deploy

4. The launcher posts to `https://gt4-reports.fm2-reports.workers.dev/v1/report` by default; set the
   `GT4_REPORTS_URL` environment variable to point it at `wrangler dev` (http://localhost:8787/v1/report) instead.
   If the Worker deploys to a different workers.dev address, update the default in launcher/GT4Launcher/Reports.cs.

For local testing, `.dev.vars` can set `GITHUB_TOKEN` and `GITHUB_API` (a stand-in for api.github.com).
