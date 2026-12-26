import { upload, publish, configured } from "./assets.js";
import { sanitize, bundle } from "./bundle.js";

const MAX_BODY = 6 << 20; // the launcher sends at most a 4 MB log, compressed
const MAX_LOG = 8 << 20; // decompressed

// Known mods only: a report can't make up labels. log: a line the game writes only with the mod on (launchers up to
// 0.9.11 send no mods list). "rygar_off names" is written with the mod off too.
const MODS = [{ id: "rygar", name: "Rygar Edition", log: /^\[ *[\d.]+\] rygar: (?!rygar_off names)/m }];

function modsOf(r, log) {
  const sent = Array.isArray(r.mods) ? r.mods : [];
  return MODS.filter((m) => sent.includes(m.id) || (log && m.log.test(log)));
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === "GET" && url.pathname === "/v2/report" && (env.PRIVATE_FILES || configured(env)))
      return new Response(null, { status: 204, headers: { "GT4-Private-Files": "2", "cache-control": "no-store" } });
    if (request.method === "GET" && url.pathname === "/") return json({ ok: true });
    if (request.method !== "POST" || !["/v1/report", "/v2/report"].includes(url.pathname)) return json({ error: "Not found." }, 404);
    if (!(request.headers.get("user-agent") || "").startsWith("GT4Launcher/")) return json({ error: "Reports come from the GT4 launcher." }, 403);

    const ip = request.headers.get("cf-connecting-ip") || "local";
    if (env.LIMITER) {
      const { success } = await env.LIMITER.limit({ key: ip });
      if (!success) return json({ error: "Too many reports from here: try again in a few minutes." }, 429);
    }
    const length = Number(request.headers.get("content-length") || 0);
    if (length > MAX_BODY) return json({ error: "That report is too big." }, 413);

    let r;
    try {
      const text = await request.text();
      if (text.length > MAX_BODY) return json({ error: "That report is too big." }, 413);
      r = JSON.parse(text);
    } catch {
      return json({ error: "That report couldn't be read." }, 400);
    }
    if (r?.kind !== "bug" || typeof r.title !== "string" || typeof r.description !== "string") return json({ error: "Unknown report kind." }, 400);

    let log = null;
    if (typeof r.log === "string" && r.log.length) {
      try {
        log = redact(await gunzip(r.log));
      } catch (e) {
        return json({ error: e.message === "too big" ? "The log is too big." : "The log couldn't be read." }, 400);
      }
    }

    const current = url.pathname === "/v2/report";
    let doc;
    if (current && log) {
      try {
        doc = JSON.parse(log);
        if (log.length > 60000 || doc?.schema !== 2 || !doc.settings || !doc.runtime ||
            !Array.isArray(doc.events) || !Array.isArray(doc.performance)) throw Error();
        doc = sanitize(doc);
      } catch {
        return json({ error: "Invalid diagnostics." }, 400);
      }
    }
    const contact = clean(r.contact, 64);
    if (doc && !env.PRIVATE_FILES && !configured(env))
      return json({ error: "Private storage unavailable. Try again later." }, 503);
    const id = crypto.randomUUID();
    const version = clean(r.version, 24).replace(/[^0-9a-z.\-]/gi, "") || "unknown";
    const mods = current ? activeMods(doc) : modsOf(r, log);
    const gh = github(env);
    let issue;
    try {
      const repo = env.LOCAL_ISSUE ? null : await gh("", "GET");
      if (!env.LOCAL_ISSUE && repo?.private !== true) return json({ error: "Reporting unavailable." }, 503);
      const files = doc ? await bundle(doc) : [];
      const title = clean(redact(r.title), 120) || "(no title)";
      const render = links => issueBody(r, id, version, mods, doc, links) +
        (contact ? "\n\n**Contact**\n\n    " + contact.replace(/[\r\n]/g, " ") : "");
      issue = await gh("/issues", "POST", {
        title, body: render(env.LOCAL_ISSUE ? files : []) + (files.length && !env.LOCAL_ISSUE ? "\n\nDiagnostics pending or unavailable." : ""),
        labels: ["bug report", `v${version}`, ...mods.map(m => m.id)],
      });
      if (files.length && env.LOCAL_ISSUE) {
        for (const file of files)
          await env.PRIVATE_FILES.put(issue.number + "/" + file.name, file.bytes, { expirationTtl: 90 * 86400 });
      } else if (files.length) {
        await upload(env, files);
        const sha = await publish(gh, repo.default_branch, issue.number, files);
        const base = `https://github.com/${env.REPORTS_REPO}/blob/${sha}/reports/${issue.number}/`;
        const links = files.map(f => ({ name: f.name, url: base + f.name }));
        await gh("/issues/" + issue.number, "PATCH", {
          body: render(links),
        });
      }
      return json({ id: `#${issue.number}` });
    } catch (e) {
      if (issue) {
        return json({ error: `Report #${issue.number} was filed but attachments could not be linked. Please don't resubmit.` }, 502);
      }
      // GitHub's status only (401: token, 403/404: its repo or permissions), never its text.
      const status = /: (\d{3}) /.exec(e.message)?.[1] || "unreachable";
      return json({ error: `The reports server couldn't save it (GitHub ${status}): try again later.` }, 502);
    }
  },
};

function json(o, status = 200) {
  return new Response(JSON.stringify(o), { status, headers: { "content-type": "application/json" } });
}

function clean(s, max) {
  return typeof s === "string" ? s.replace(/[\u0000-\u0008\u000b-\u001f]/g, "").trim().slice(0, max) : "";
}

// The launcher redacts before sending; this catches older launchers and anything it missed.
function redact(text) {
  return text
    .replace(/([A-Za-z]:[\\/](?:Users|Documents and Settings)[\\/])[^\\/\r\n"]+/gi, "$1<user>")
    .replace(/((?:[A-Za-z]:)?[\\/]home[\\/])[^\\/\r\n"]+/gi, "$1<user>");
}

async function gunzip(b64) {
  const bytes = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"));
  const reader = stream.getReader();
  const parts = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.length;
    if (total > MAX_LOG) throw new Error("too big");
    parts.push(value);
  }
  return new TextDecoder().decode(await new Blob(parts).arrayBuffer());
}

function github(env) {
  return async (path, method, body) => {
    if (env.LOCAL_ISSUE) return env.LOCAL_ISSUE(body);
    // GITHUB_API: a local stand-in for testing (.dev.vars)
    const res = await fetch(`${env.GITHUB_API || "https://api.github.com"}/repos/${env.REPORTS_REPO}${path}`, {
      method, redirect: "error",
      headers: {
        authorization: `Bearer ${env.GITHUB_TOKEN}`,
        accept: "application/vnd.github+json",
        "x-github-api-version": "2022-11-28",
        "user-agent": "gt4-reports",
        "content-type": "application/json",
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
    if (!res.ok) throw Object.assign(Error(`${method} ${path}: ${res.status} `), { status: res.status });
    return res.json();
  };
}

function activeMods(doc) {
  const state = doc?.runtime ?? {};
  const mods = [];
  if (state.rygar_active === "1") mods.push(MODS[0]);
  if (state.ztune_active === "1") mods.push({ id: "ztune", name: "Z-tune" });
  if (doc?.edition === "specii" || state.specii_files) mods.push({ id: "specii", name: doc.edition === "specii" ? "Spec II executable" : "Spec II image" });
  return mods;
}

function issueBody(r, id, version, mods, doc, files) {
  const s = r.system ?? {};
  const row = (k, v) => v ? `| ${k} | ${clean(String(v), 200).replace(/[|\r\n]/g, " ")} |\n` : "";
  const quote = t => clean(redact(t || ""), 8000).replace(/^/gm, "> ");
  const cfg = doc?.settings ?? {}, state = doc?.runtime ?? {}, race = doc?.race ?? {};
  const n = v => typeof v === "number" && Number.isFinite(v) ? v : "?";
  const flag = v => v === 1 || v === "1" ? "on" : v === 0 || v === "0" ? "off" : "?";
  const code = v => typeof v === "string" && /^[a-zA-Z0-9_]{1,48}$/.test(v) ? v : "?";
  const present = v => v === "1" ? "present" : v === "0" ? "missing" : "?";
  const details = [];
  if (doc) {
    if (/^[0-9a-f]{7,40}$/.test(state.revision)) details.push(row("Build", state.revision));
    if (["US 1.01", "US 1.00", "US", "Online / Spec II"].includes(state.disc)) details.push(row("Disc", state.disc));
    if (["card folder", "save folder", "ZIP", "PSU", "card image"].includes(state.import)) details.push(row("Imported from", state.import));
    if (race.course) details.push(row("Race", `${code(race.course)} · ${code(race.firstCar)} · ${n(race.cars)} cars`));
    const clock = doc.events.find(e => typeof e === "string" && /^\d+\.\d+  weather start \d\d:\d\d$/.test(e));
    if (clock) details.push(row("Weather", `${clock.slice(-5)} in game · seed ${n(race.weatherSeed)}`));
    if (cfg.width) details.push(row("Display", `${n(cfg.width)} × ${n(cfg.height)} · scale ${cfg.render_scale === 0 ? "native" : n(cfg.render_scale) + "×"} · VSync ${flag(cfg.vsync)}`));
    if (cfg.physics_hz) {
      const policy = state.interpolation_allowed === "0" && cfg.frame_interpolation === 1
        ? (state.uncapped_physics === "1" ? "disabled by uncapped physics" : "disabled at runtime")
        : flag(state.interpolation_allowed ?? cfg.frame_interpolation);
      details.push(row("Timing", `${n(cfg.physics_hz)} Hz physics · interpolation ${policy}`));
    }
    if (cfg.old_renderer !== undefined) details.push(row("Graphics", `${cfg.old_renderer === 1 ? "Legacy" : "Native"} renderer · MSAA ${cfg.msaa === 0 ? "off" : n(cfg.msaa)} · RT shadows ${flag(cfg.rt_shadows)}`));
    const overridden = ["msaa", "native_lines", "sharp_textures", "rt_shadows", "ss_lighting", "scene_lines", "hdr", "width", "height"]
      .filter(k => Object.hasOwn(doc.requestedOverrides ?? {}, k))
      .map(k => `${k} ${n(doc.requestedOverrides[k])} → ${n(cfg[k])}`);
    if (overridden.length) details.push(row("Overrides", overridden.join(", ")));
    if (state.rygar_active === "1" || state.ztune_active === "1") {
      const off = [doc.rygarOff, doc.evoOff].flatMap(a => Array.isArray(a) ? a.slice(0, 40).map(code) : []);
      if (off.length) details.push(row("Disabled features", off.join(", ")));
    }
    if (state.mods !== undefined) details.push(row("External mods", `${code(state.mods)} detected · ${code(state.conflicts)} file conflicts`));
    for (const [k, label] of [["retail", "GT4 save"], ["specii", "Spec II save"]]) {
      const data = state[k + "_data"], garage = state[k + "_garage"];
      if (data !== undefined && (!race.course || data === "1" || garage === "1"))
        details.push(row(label, `Data ${present(data)} · garage ${present(garage)}`));
    }
    const reads = doc.events.filter(e => typeof e === "string" &&
      /^\d+\.\d+  (retail save|Spec II save|garage) read \d+ of \d+ bytes$/.test(e));
    if (reads.length) details.push(row("Card reads", reads.slice(-2).map(e => e.split("  ")[1]).join(" · ")));
    for (const k of ["retail_data", "retail_garage"])
      if (state[k + "_size_ok"] === "0") details.push(row("Card warning", k + " has an unexpected size"));
    if (state.driver_entry_shown === "1") details.push(row("Save flow", "Driver name entry appeared"));
    if (state.cpu_threads && state.ram_gb) details.push(row("System", `${code(state.cpu_threads)} CPU threads · ${code(state.ram_gb)} GB RAM`));
    if (state.vram_mb) details.push(row("Active GPU", `PCI ${code(state.vendor)} / ${code(state.model)} · ${code(state.vram_mb)} MB VRAM`));
    if (state.card_source) details.push(row("Mounted card", code(state.card_source)));
    if (state.launch) details.push(row("Launch", code(state.launch)));
    if (doc.exit) details.push(row("Last state", doc.exit === "no_exit_record" ? "No exit recorded" : code(doc.exit)));
  }
  return quote(r.description) + "\n\n| | |\n|---|---|\n" +
    row("Version", version) + row("Mods on", mods.map(m => m.name).join(", ") || (state.rygar_active === "0" && state.ztune_active === "0" ? "No built-in mods" : "")) +
    details.join("") + row("OS", s.os) + row("GPU", s.gpu) + row("GPU driver", s.driver) +
    row("Report", id) + (files.length ? "\n**Private files**\n\n" +
      files.map(({ name, url }) => url ? `- [${name}](${url})` : `- ${name}`).join("\n") : "");
}
