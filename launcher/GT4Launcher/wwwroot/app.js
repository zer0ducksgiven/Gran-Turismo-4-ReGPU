"use strict"
// The launcher's page: state from the host (Bridge.cs) drawn; every change saved back to gt4.ini.
// The same page as the FM2 and PGR4 launchers', with GT4's settings.

const $ = (id) => document.getElementById(id)
let state = null
let update = null
let nextId = 1
const pending = new Map()

// ---- host calls

// (host: wwwroot/host.js, the window's message channel)
if (host) host.addEventListener("message", (e) => {
  const m = e.data
  if (m.event === "progress") return onProgress(m.data)
  const p = pending.get(m.id)
  if (!p) return
  pending.delete(m.id)
  m.ok ? p.resolve(m.result) : p.reject(new Error(m.error))
})

function call(cmd, args) {
  if (!host) return Promise.reject(new Error("Not running inside the launcher."))
  const id = nextId++
  return new Promise((resolve, reject) => {
    pending.set(id, { resolve, reject })
    host.postMessage({ id, cmd, args })
  })
}

// ---- helpers

function el(tag, cls, text) {
  const e = document.createElement(tag)
  if (cls) e.className = cls
  if (text !== undefined) e.textContent = text
  return e
}
function size(bytes) {
  if (bytes >= 1073741824) return (bytes / 1073741824).toFixed(2) + " GB"
  if (bytes >= 1048576) return (bytes / 1048576).toFixed(1) + " MB"
  return Math.max(1, Math.round(bytes / 1024)) + " KB"
}
function toast(text, good) {
  const t = $("toast")
  t.textContent = text
  t.className = "toast" + (good ? " good" : "")
  t.hidden = false
  clearTimeout(toast.timer)
  toast.timer = setTimeout(() => { t.hidden = true }, 5000)
}
function confirmBox(title, text, yes) {
  return new Promise((resolve) => {
    $("confirm-title").textContent = title
    $("confirm-text").textContent = text
    $("confirm-yes").textContent = yes || "OK"
    const box = $("confirm")
    box.hidden = false
    box.onclick = (e) => {
      const c = e.target.dataset && e.target.dataset.choice
      if (!c && e.target !== box) return
      box.hidden = true
      resolve(c === "yes")
    }
  })
}
async function guarded(fn) {
  try { return await fn() } catch (e) { toast(e.message) }
}

// ---- tooltips: any element with data-tip, shown after a short hover

let tipTimer = 0
let tipFor = null
document.addEventListener("mouseover", (e) => {
  const t = e.target.closest && e.target.closest("[data-tip]")
  if (t === tipFor) return
  hideTip()
  if (!t) return
  tipFor = t
  tipTimer = setTimeout(() => showTip(t), 450)
})
document.addEventListener("mousedown", hideTip)
document.addEventListener("scroll", hideTip, true)
function showTip(t) {
  const tip = $("tooltip")
  tip.textContent = t.dataset.tip
  tip.hidden = false
  const r = t.getBoundingClientRect()
  const w = tip.offsetWidth, h = tip.offsetHeight
  let x = r.left + Math.min(r.width / 2, 120) - 20
  let y = r.bottom + 8
  if (y + h > innerHeight - 8) y = r.top - h - 8
  x = Math.max(8, Math.min(x, innerWidth - w - 8))
  tip.style.left = x + "px"
  tip.style.top = y + "px"
  requestAnimationFrame(() => tip.classList.add("on"))
}
function hideTip() {
  clearTimeout(tipTimer)
  tipFor = null
  const tip = $("tooltip")
  tip.classList.remove("on")
  tip.hidden = true
}

// ---- tabs

const PAGES = ["play", "graphics", "enhancements", "settings", "updates"]
$("tabs").onclick = (e) => {
  const b = e.target.closest("button")
  if (!b) return
  for (const t of $("tabs").children) t.classList.toggle("on", t === b)
  for (const p of PAGES) $("page-" + p).hidden = p !== b.dataset.tab
  refresh()
}

// ---- drawing

function fill(select, items, value) {
  select.replaceChildren()
  for (const it of items) {
    const o = el("option", "", it.name)
    o.value = String(it.value)
    select.append(o)
  }
  select.value = String(value)
  if (select.selectedIndex < 0 && select.options.length) select.selectedIndex = select.options.length - 1
}
const fpsName = (f) => f ? f + " fps" : "Unlimited"
const res = (r) => r.replace("x", " × ")

function render() {
  const s = state, set = s.settings, o = s.options, c = s.checks
  $("version").textContent = "Version " + s.version + " · native PC port"

  const chips = $("chips")
  chips.replaceChildren()
  const chip = (cls, text, tip) => { const ch = el("span", "chip " + cls); ch.append(el("span", "dot"), text); if (tip) ch.dataset.tip = tip; chips.append(ch) }
  chip(c.exe ? "ok" : "bad", c.exe ? "gt4pc.exe" : "gt4pc.exe missing", "The PC port of the game, in this install.")
  chip(c.disc ? "ok" : "bad", c.disc ? "Disc image" : "No disc image", "Your own Gran Turismo 4 disc as an .iso: the game reads its data from it.")
  chip(c.save ? "ok" : "warn", c.save ? "Save data" : "No save yet", "Your GT4 save on the memory card (made the first time you play).")
  chip(c.running ? "warn" : "ok", c.running ? "Game running" : "Not running")

  // play page
  $("disc-name").textContent = c.discName || "None picked"
  $("disc-name").classList.toggle("missing", !c.disc)
  $("disc-note").textContent = c.discName && !c.disc ? "That disc image isn't there any more: choose it again." : ""
  $("disc-pick").disabled = c.running

  $("summary").replaceChildren()
  const line = (label, value) => { const d = el("div"); d.append(label + ": "); d.append(el("b", "", value)); $("summary").append(d) }
  line("Display", set.fullscreen ? "Fullscreen" : `${res(set.resolution)} window`)
  line("Aspect", (o.aspects.find((a) => a.value === set.aspect) || { name: "Fill the screen" }).name)
  line("Internal resolution", (o.renderScale.find((r) => r.value === set.renderScale) || { name: set.renderScale + "x" }).name)
  line("Frame rate", `${fpsName(set.maxFps)}, VSync ${set.vsync ? "on" : "off"}${set.frameInterpolation ? ", high frame rate races" : ""}`)
  const ui = o.uiUpscale.find((u) => u.value === set.uiUpscale) || o.uiUpscale[0]
  line("Sharp UI", ui.value === "off" ? "Off" : `For ${ui.name}${set.uiFont ? ", PC font" : ""}`)
  line("Ultracam", set.chaseCamera ? "On" : "Off")

  const cl = $("checklist")
  cl.replaceChildren()
  const item = (ok, text) => { const d = el("div", "check-item " + (ok ? "ok" : "bad")); d.append(el("span", "dot"), text); cl.append(d) }
  item(c.exe, c.exe ? "gt4pc.exe found" : "gt4pc.exe is missing from this install")
  item(c.disc, c.disc ? `Disc image: ${c.discName}` : "Choose your Gran Turismo 4 disc image")
  $("launch").disabled = !c.exe || !c.disc || c.running
  $("launch").textContent = c.running ? "Running" : "Play"

  // graphics page
  fill($("resolution"), o.resolutions.map((r) => ({ value: r, name: res(r) })), set.resolution)
  $("resolution").disabled = set.fullscreen
  for (const b of $("display").children) b.classList.toggle("on", (b.dataset.full === "1") === set.fullscreen)
  fill($("aspect"), o.aspects, set.aspect)
  fill($("renderScale"), o.renderScale, set.renderScale)
  fill($("maxFps"), o.fps.map((f) => ({ value: f, name: fpsName(f) })), o.fps.includes(set.maxFps) ? set.maxFps : 0)
  if (!o.fps.includes(set.maxFps)) { const x = el("option", "", fpsName(set.maxFps)); x.value = String(set.maxFps); $("maxFps").append(x); $("maxFps").value = String(set.maxFps) }
  for (const k of ["vsync", "frameInterpolation", "clarity", "deflicker", "chaseCamera"]) $(k).classList.toggle("on", !!set[k])

  // enhancements page
  const seg = $("uiUpscale")
  if (seg.children.length !== o.uiUpscale.length) {
    seg.replaceChildren()
    for (const u of o.uiUpscale) { const b = el("button", "", u.name); b.dataset.value = u.value; seg.append(b) }
  }
  for (const b of seg.children) b.classList.toggle("on", b.dataset.value === ui.value)
  const low = ui.value !== "off" && set.renderScale < ui.scale
  $("ui-note").textContent = ui.value === "off" ? "Off: the menus and HUD are drawn from the PS2's own art, as on the PS2."
    : low ? `The internal resolution (${set.renderScale}x) is below what ${ui.name} needs (${ui.scale}x): the sharper art is drawn smaller than it could be.`
    : `Menus, fonts and the race HUD are drawn ${ui.scale}x larger, for a ${ui.name} display.`
  const fontFile = /\.(ttf|otf|ttc)$/i.test(set.uiFont || "")
  const fontName = fontFile ? set.uiFont.split(/[\\/]/).pop() : set.uiFont
  fill($("uiFont"), [{ value: o.bundledFont, name: `${o.bundledFont} (comes with the port)` }, { value: "", name: "The game's own lettering" }]
    .concat(set.uiFont && set.uiFont !== o.bundledFont && !o.fonts.includes(set.uiFont) ? [{ value: set.uiFont, name: fontFile ? `File: ${fontName}` : set.uiFont }] : [])
    .concat(o.fonts.map((f) => ({ value: f, name: f }))), set.uiFont || "")
  $("uiFont").disabled = ui.value === "off"
  $("font-pick").disabled = ui.value === "off"
  $("font-note").textContent = ui.value === "off" ? "Text font needs Sharp UI (1080p or 1440p)."
    : set.uiFont ? `The game's text is drawn from ${fontName}.` : "Text is the PS2's lettering, redrawn larger."
  $("ui-match").hidden = !low
  $("ui-match").textContent = low ? `Match internal resolution (${ui.scale}x)` : "Match internal resolution"

  // settings page
  const kv = (box, rows) => { box.replaceChildren(); for (const [k, v] of rows) box.append(el("div", "k", k), el("div", "v", v)) }
  kv($("memcard"), [["Card", s.paths.memcard], ["GT4 save", c.save ? "Yes" : "Not yet"]])
  kv($("folders"), [["Install", s.paths.root], ["Game", s.paths.game], ["Settings", s.paths.settings]])
}

function renderUpdate() {
  const u = update
  $("v-installed").textContent = (u && u.installed) || (state && state.version) || "-"
  $("v-latest").textContent = (u && u.latest) || "-"
  $("update-badge").hidden = !(u && u.available)
  const us = $("update-state")
  if (!u || !u.latest) { us.textContent = ""; us.className = "update-state" }
  else if (u.available) { us.textContent = `Version ${u.latest} is available.`; us.className = "update-state new" }
  else { us.textContent = "You're on the latest version."; us.className = "update-state ok" }
  $("update-apply").disabled = !(u && u.available && u.hasPatch) || (state && state.checks.running)
  $("update-apply").textContent = u && u.patchBytes ? `Download & install (${size(u.patchBytes)})` : "Download & install"
  $("notes-title").textContent = u && u.name ? u.name : "Release notes"
  if (!u) return // still asking GitHub (or it failed: checkUpdates says so)
  const n = $("notes")
  n.replaceChildren()
  if (u.notes) n.append(...markdown(u.notes))
  else n.append(el("div", "empty", "No notes for this release."))
}

// A small Markdown subset (what the release notes use): headings, bullet lists, **bold**, `code`, paragraphs.
function markdown(text) {
  const out = []
  let list = null
  const inline = (s, into) => {
    for (const part of s.split(/(\*\*[^*]+\*\*|`[^`]+`)/)) {
      if (part.startsWith("**") && part.endsWith("**")) into.append(el("b", "", part.slice(2, -2)))
      else if (part.startsWith("`") && part.endsWith("`")) into.append(el("code", "", part.slice(1, -1)))
      else if (part) into.append(part.replace(/\[([^\]]+)\]\([^)]+\)/g, "$1"))
    }
    return into
  }
  for (const raw of text.replace(/\r/g, "").split("\n")) {
    const line = raw.trim()
    if (/^[-*] /.test(line)) {
      if (!list) { list = el("ul"); out.push(list) }
      list.append(inline(line.slice(2), el("li")))
      continue
    }
    list = null
    if (!line || line.startsWith("🤖")) continue
    const h = line.match(/^#+\s*(.*)$/)
    out.push(h ? inline(h[1], el("h3")) : inline(line, el("p")))
  }
  return out
}

// ---- settings changes

let saveTimer = 0
function change(patch) {
  Object.assign(state.settings, patch)
  render()
  clearTimeout(saveTimer)
  saveTimer = setTimeout(() => guarded(async () => { state = await call("save", state.settings); render() }), 250)
}
$("resolution").onchange = (e) => change({ resolution: e.target.value })
$("aspect").onchange = (e) => change({ aspect: e.target.value })
$("renderScale").onchange = (e) => change({ renderScale: +e.target.value })
$("maxFps").onchange = (e) => change({ maxFps: +e.target.value })
$("display").onclick = (e) => { const b = e.target.closest("button"); if (b) change({ fullscreen: b.dataset.full === "1" }) }
for (const k of ["vsync", "frameInterpolation", "clarity", "deflicker", "chaseCamera"]) $(k).onclick = () => change({ [k]: !state.settings[k] })
$("uiUpscale").onclick = (e) => { const b = e.target.closest("button"); if (b) change({ uiUpscale: b.dataset.value }) }
$("uiFont").onchange = (e) => change({ uiFont: e.target.value })
$("font-pick").onclick = () => guarded(async () => { clearTimeout(saveTimer); await call("save", state.settings); state = await call("font.pick"); render() })
$("ui-match").onclick = () => {
  const ui = state.options.uiUpscale.find((u) => u.value === state.settings.uiUpscale)
  if (ui) change({ renderScale: Math.max(state.settings.renderScale, ui.scale) })
}

// ---- actions

$("launch").onclick = () => guarded(async () => {
  const status = $("status")
  $("launch").disabled = true
  status.className = "status"
  status.textContent = "Starting…"
  try {
    clearTimeout(saveTimer)
    await call("launch", { settings: state.settings })
    status.className = "status done"
    status.textContent = "Game started."
    setTimeout(refresh, 2500)
  } catch (e) {
    status.className = "status error"
    status.textContent = e.message
    $("launch").disabled = false
  }
})
$("disc-pick").onclick = () => guarded(async () => {
  const had = state.settings.disc
  state = await call("disc.pick")
  render()
  if (state.settings.disc && state.settings.disc !== had) toast("Disc image set.", true)
})
for (const b of document.querySelectorAll("[data-open]")) b.onclick = () => guarded(() => call("open", b.dataset.open))
$("open-log").onclick = () => guarded(() => call("log"))

async function checkUpdates(quiet) {
  try {
    update = await call("update.check")
    renderUpdate()
  } catch (e) {
    const none = e.message.startsWith("No releases")
    if (!quiet) toast(none ? e.message : "Couldn't reach GitHub: " + e.message)
    $("notes").replaceChildren(el("div", "empty", none ? e.message : "Couldn't reach GitHub. Check your connection and try again."))
  }
}
$("update-check").onclick = () => checkUpdates(false)
$("update-page").onclick = () => guarded(() => call("url", (update && update.page) || "https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases"))
$("update-apply").onclick = () => guarded(async () => {
  if (!await confirmBox(`Install ${update.latest}?`, "The patch is downloaded from GitHub and installed over this install. Your save, disc image and settings are kept.", "Install")) return
  $("update-apply").disabled = true
  $("update-check").disabled = true
  $("progress").classList.add("on")
  $("update-status").className = "status"
  try {
    const r = await call("update.apply")
    update = r.update
    state = r.state
    render()
    renderUpdate()
    $("update-status").className = "status done"
    $("update-status").textContent = `Installed ${r.files} file${r.files === 1 ? "" : "s"}.`
    if (r.launcherChanged && await confirmBox("Restart the launcher?", "The update includes a new launcher. Restart it now to use the new version.", "Restart")) await call("restart")
  } catch (e) {
    $("update-status").className = "status error"
    $("update-status").textContent = e.message
    renderUpdate()
  } finally {
    $("update-check").disabled = false
    $("progress").classList.remove("on")
  }
})
function onProgress(d) {
  $("progress").querySelector(".bar").style.width = Math.round(d.p * 100) + "%"
  $("update-status").textContent = d.text
}

async function refresh() {
  await guarded(async () => { state = await call("state"); render(); renderUpdate() })
}

// ---- the header cube: GT4's menu chime (read from the user's disc, DiscSound.cs), then the About box

let chime = null // { disc, audio }: per picked disc ("" lets the host find one in the install)
async function loadChime(quiet) {
  const disc = state ? state.settings.disc || "" : ""
  if (!chime || chime.disc !== disc || (!chime.audio && !quiet)) {
    try { chime = { disc, audio: new Audio(await call("sound.ok")) } }
    catch (e) { chime = { disc, audio: null }; if (!quiet) toast(e.message) }
  }
  return chime.audio
}
$("mark-btn").addEventListener("click", async () => {
  $("about-version").textContent = "Version " + (state ? state.version : "-")
  $("about").hidden = false
  const audio = await loadChime(false)
  if (audio) { audio.currentTime = 0; audio.play().catch((e) => toast("Couldn't play the chime: " + e.message)) }
})
$("about").addEventListener("click", (e) => {
  if (e.target.dataset.url) return call("url", e.target.dataset.url).catch((x) => toast(x.message))
  if (e.target === $("about") || e.target.hasAttribute("data-close")) $("about").hidden = true
})
document.addEventListener("keydown", (e) => { if (e.key === "Escape") $("about").hidden = true })

const startTab = document.querySelector(`#tabs [data-tab="${location.hash.slice(1)}"]`)
if (startTab) startTab.click()
refresh().then(() => { loadChime(true); checkUpdates(true) })
setInterval(() => { if (!document.hidden && $("confirm").hidden && $("about").hidden && document.activeElement.tagName !== "SELECT") refresh() }, 5000)
