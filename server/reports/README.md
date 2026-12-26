# Report receiver

Run `npm run dev` with Node 24 here. Set `GT4_REPORTS_URL=http://127.0.0.1:8787/v2/report`
for the launcher. The loopback server saves a simulated issue and its files under
`~/.gt4-diagnostics-local/90/<uuid>/`. It has no read endpoint and needs no credentials.
It removes expired local copies at startup and hourly while running. The 90-day limit
applies only to this test harness. Run `npm test` to exercise the receiver offline.

## Submission

The existing Report tab previews a bounded document built from recognized game records.
The launcher checks for the `GT4-Private-Files: 2` header on `GET /v2/report` before sending
contact details or the gzip/base64 preview. The server independently selects known fields,
settings and event formats. Regenerate the setting and feature lists with `node schema.mjs`
after changing their native definitions. Older logs on `/v1/report` are used for mod detection
and discarded. The server ignores install IDs.

The version and system summary accompany reports even when attachments are off. Contact
details appear only in the issue body. Treat the title, description and technical summary
as potentially identifying. Restrict access to all reports. Issue edits can leave history.
Review retention and privacy notices before enabling uploads. Deleting a link or pointer
does not purge Git history, downloaded copies or stored Git LFS objects.

## Worker setup

Configure `REPORTS_REPO` as owner/name, `LFS_USER` as the GitHub account and `GITHUB_TOKEN`
as a Worker secret with Issues and Contents read/write limited to the destination.
The receiver checks repository visibility before creating each issue. Use an initialized
private destination with Git LFS enabled, a writable default branch and sufficient storage
and bandwidth. Keep credentials off clients. Test the account's LFS access before rollout.

The Worker creates the issue first, uploads objects through the LFS batch API and commits
the pointers together under `reports/<number>/`. It then adds links pinned to that commit.
If publication fails, check the existing issue and folder before retrying. Unlinked objects
can remain after a failed transfer. No scheduled deletion is performed on GitHub.

Each diagnostic file over 1 MiB is split on UTF-8 boundaries. The manifest lists the ordered
parts, byte lengths and SHA-256 digests. The launcher preview remains limited to 60,000
characters. For a checkout with Git LFS installed, update the checkout, then run

    git -C "$CHECKOUT" lfs pull --include="reports/$NUMBER/**"
    python3 tools/report_files.py "$NUMBER" --checkout "$CHECKOUT" --out build/report-example

See [session reproduction](../../docs/REPORT-DIAGNOSTICS.md) for using the verified files.
