"use strict"
// The launcher's page: state from the host (Bridge.cs) drawn; every change saved back to gt4.ini.
// Its settings, by the ids of their controls. What is on the screen, and moving about in it, is shell.js.

const $ = (id) => document.getElementById(id)

let state = null
let update = null
let nextId = 1
const pending = new Map()

// ---- host calls

// what the launcher tells of its own accord, by its name: garage and pads are home.js's and shell.js's
const events = { progress: (d) => onProgress(d), specii: (d) => onSpecIIProgress(d), wheel: (d) => wmEvent(d) }

// (host: wwwroot/host.js, the window's message channel)
if (host) host.addEventListener("message", (e) => {
  const m = e.data
  if (m.event) return events[m.event] && events[m.event](m.data)
  const p = pending.get(m.id)
  if (!p) return
  pending.delete(m.id)
  m.ok ? p.resolve(m.result) : p.reject(new Error(m.error))
})

// What was changed and isn't in gt4.ini yet. An answer on its way when a choice is made doesn't know of it:
// without this it put the old value back, and the choice was never saved.
const unsaved = {}

function call(cmd, args) {
  if (!host) return Promise.reject(new Error("Not running inside the launcher."))
  const id = nextId++, sent = args && args.settings ? { ...unsaved } : {}
  const written = () => { for (const k in sent) if (unsaved[k] === sent[k]) delete unsaved[k] }
  return new Promise((resolve, reject) => {
    pending.set(id, {
      resolve: (r) => { written(); if (r && r.settings && r.shown) Object.assign(r.settings, unsaved); resolve(r) },
      reject: (e) => { written(); reject(e) },
    })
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
  return askBox(title, text, yes).then((v) => v !== null)
}
// The same dialog with a text box (opts.input: its starting text) or a list (opts.options: [{value, name}]):
// resolves to what was entered or picked, or null when cancelled.
let answer = null // what closes the question that is open
function askBox(title, text, yes, opts) {
  opts = opts || {}
  return new Promise((resolve) => {
    $("confirm-title").textContent = title
    $("confirm-text").textContent = text
    $("confirm-yes").textContent = yes || "OK"
    $("confirm").querySelector("[data-choice=no]").hidden = !!opts.say
    const input = $("confirm-input"), select = $("confirm-select")
    input.hidden = opts.input === undefined
    select.hidden = !opts.options
    if (!input.hidden) input.value = opts.input
    if (opts.options) fill(select, opts.options, opts.options.length ? opts.options[0].value : "")
    const box = $("confirm")
    openLayer(box, null, opts.say ? "disable" : "ok")
    if (!input.hidden) { input.focus(); input.select() }
    const done = answer = (ok) => {
      answer = null
      input.onkeydown = null
      closeLayer(box)
      resolve(!ok ? null : !input.hidden ? input.value.trim() : opts.options ? select.value : true)
    }
    input.onkeydown = (e) => { if (e.key === "Enter") done(true); if (e.key === "Escape") done(false) }
    box.onclick = (e) => {
      const c = e.target.dataset && e.target.dataset.choice
      if (!c && e.target !== box) return
      done(c === "yes")
    }
  })
}
async function guarded(fn) {
  try { return await fn() } catch (e) { toast(e.message) }
}

// An option that can't be changed now is greyed, and says why when it is chosen (shell.js, whyNot). `why`: the reason, or
// nothing when it can be changed. (`disabled` is only for what is busy for a moment.)
function block(e, why) {
  if ((e.dataset.why || "") === (why || "")) return
  if (why) { e.dataset.why = why; e.setAttribute("aria-disabled", "true") } else { delete e.dataset.why; e.removeAttribute("aria-disabled") }
  if (e.tagName === "INPUT" && e.type !== "range") e.readOnly = !!why
  const row = e.closest(".toggle-row, .field")
  if (row) row.classList.toggle("off", !!row.querySelector("[data-why]"))
}
const CLOSE_GAME = "The game is running. Close it first."
// for what takes whole rows with it
function blockRows(rows, why) { for (const row of document.querySelectorAll(rows)) for (const e of row.querySelectorAll("select, input, .switch, .ghost")) block(e, why) }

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

const NEED_ZTUNE = "This is part of Z-tune. Turn Z-tune on first: it has its own page, Z-tune, on the bar."
function render() {
  const s = state, set = s.settings, o = s.options, c = s.checks
  $("disc-name").textContent = c.discName || "None picked"
  $("disc-name").classList.toggle("missing", !c.disc)
  $("disc-note").textContent = c.discName && !c.disc ? "That disc image isn't there any more: choose it again." : ""
  block($("disc-pick"), c.running && CLOSE_GAME)

  const free = set.physicsHz > 60 // races run uncapped then, and the high frame rate option is off (gt4_race_free)

  // graphics pages
  fill($("resolution"), o.resolutions.map((r) => ({ value: r, name: res(r) })), set.resolution)
  block($("resolution"), set.fullscreen && "Fullscreen always uses your display's own size. Set Display to Window to choose another one.")
  fill($("display"), [{ value: "0", name: "Window" }, { value: "1", name: "Fullscreen" }], set.fullscreen ? "1" : "0")
  fill($("aspect"), o.aspects, set.aspect)
  fill($("renderScale"), o.renderScale, set.renderScale)
  fill($("carDetail"), o.carDetails, set.carDetail)
  fill($("maxFps"), o.fps.map((f) => ({ value: f, name: fpsName(f) })), o.fps.includes(set.maxFps) ? set.maxFps : 0)
  const hzName = (h) => h === 60 ? "60 Hz (PS2)" : h + " Hz"
  const hz = o.physicsHz.includes(set.physicsHz) ? o.physicsHz : [...o.physicsHz, set.physicsHz].sort((x, y) => x - y) // a rate set by hand
  fill($("physicsHz"), hz.map((h) => ({ value: h, name: hzName(h) })), set.physicsHz)
  fill($("menuFps"), o.menuFps.map((f) => ({ value: f, name: f === 60 ? "60 fps (GT4's own)" : f + " fps" })), set.menuFps)
  fill($("gridCars"), o.gridCars.map((n) => ({ value: n, name: n === 6 ? "6 cars (GT4's own)" : n + " cars" })), set.gridCars)
  const laps = o.lapMultipliers.includes(set.lapMultiplier) ? o.lapMultipliers : [...o.lapMultipliers, set.lapMultiplier].sort((x, y) => x - y) // one set by hand
  fill($("lapMultiplier"), laps.map((m) => ({ value: m, name: m === 1 ? "1x (GT4's own laps)" : m + "x" })), set.lapMultiplier)
  fill($("startType"), o.startTypes, set.startType)
  fill($("aiDrivers"), o.aiDrivers, set.aiDrivers)
  const paces = o.aiStrengths.includes(set.aiStrength) ? o.aiStrengths : [...o.aiStrengths, set.aiStrength].sort((x, y) => x - y) // one set by hand
  fill($("aiStrength"), paces.map((p) => ({ value: p, name: p + "%" })), set.aiStrength)
  fill($("drivingAids"), o.drivingAids, set.drivingAids)
  // (custom: what was set on the game's own Controller page; nothing yet: whatever the save has)
  const other = set.padLayout === "custom" ? [{ value: "custom", name: "My own (set in the game)" }] : o.padLayouts.some((l) => l.value === set.padLayout) ? [] : [{ value: set.padLayout, name: "As in the save" }]
  fill($("padLayout"), [...o.padLayouts, ...other], set.padLayout)
  if (!o.fps.includes(set.maxFps)) { const x = el("option", "", fpsName(set.maxFps)); x.value = String(set.maxFps); $("maxFps").append(x); $("maxFps").value = String(set.maxFps) }
  for (const k of ["vsync", "frameInterpolation", "clarity", "rtReflections", "rtCarShadows", "texturePacks", "deflicker", "perfOverlay", "sharpUi", "clearSound", "triggerEffects", "controllerBackground", "lookCamera", "showroomRotate", "gt3Camera", "chaseCamera", "skipMissionWait", "coop", "vspec", "ultrawide", "ffbInvert", "tonemap", "oldRenderer", "telemetry", "discordStatus", "legacySpecII", "useSpecIIImage", "specIISounds", "specIIEventChanges"]) $(k).classList.toggle("on", !!set[k])
  renderEurope(set)
  renderEvo(set)
  renderModules()
  const oldSpecII = state.checks.specii && set.legacySpecII // the old Spec II build: only where it is installed already
  $("legacy-panel").hidden = !state.checks.specii
  $("legacy-body").hidden = !oldSpecII
  fill($("telemetryFormat"), [{ value: "fm7", name: "Forza Motorsport 7" }, { value: "horizon", name: "Forza Horizon 4 / 5" }], set.telemetryFormat)
  if (document.activeElement !== $("telemetryTarget")) $("telemetryTarget").value = set.telemetryTarget
  blockRows("#telemetryFormat-field, #telemetryTarget-field", !set.telemetry && "This is part of Telemetry out. Turn Telemetry out on first.")
  const old = set.oldRenderer && "The older renderer can't draw this. Turn Older renderer off first: it is under Graphics, Advanced, Fixes."
  blockRows(".new-renderer-only", old)
  document.body.classList.toggle("linux", state.platform === "linux")
  document.body.classList.toggle("mac", state.platform === "mac")
  if (state.platform === "mac") macWords()
  block($("frameInterpolation"), free && `Races already draw as many pictures as they can, because the physics run at ${set.physicsHz} Hz. This option is for physics at 60 Hz.`)
  if (free) $("frameInterpolation").classList.remove("on")
  $("hfr-sub").textContent = free ? `Off: races run uncapped at ${set.physicsHz} Hz physics` : "Pictures between the game's steps"

  renderWheel()

  // enhancements page
  const custom = set.stickDeadzoneLeft >= 0 || set.stickDeadzoneRight >= 0 // (one left at auto by hand: shown at the start size)
  $("stickDeadzones").classList.toggle("on", custom)
  $("stickDeadzones-sub").textContent = custom ? "Set below, in percent of the stick's travel" : "Off: the usual size for your controller"
  for (const k of ["stickDeadzoneLeft", "stickDeadzoneRight"]) {
    const v = set[k] >= 0 ? set[k] : stickDeadzoneStart
    $(k).disabled = !custom
    $(k).closest("label").hidden = !custom
    if (document.activeElement !== $(k)) $(k).value = v
    $(k + "-v").textContent = set[k] >= 0 ? v + " %" : "auto"
  }
  for (const k of ["randomPrizes", "randomTracks"]) {
    $(k).classList.toggle("on", set.vspec && set[k])
    block($(k), !set.vspec && NEED_ZTUNE)
  }
  $("random-off").hidden = set.vspec
  $("seed-field").hidden = $("seed-hint").hidden = !set.vspec || !(set.randomPrizes || set.randomTracks)
  if (document.activeElement !== $("randomSeed")) $("randomSeed").value = set.randomSeed
  const gauges = $("raceGauge")
  if (gauges.children.length !== o.raceGauges.length)
    gauges.replaceChildren(...o.raceGauges.map((g) => {
      const b = el("button", "gauge"), img = newArt(`gauge_${g.value}.jpg`, "", { cover: [.5, 1] })
      b.dataset.value = g.value
      b.dataset.tip = GAUGE_TIPS[g.value] || g.about
      b.setAttribute("role", "radio")
      b.append(img, el("span", "gauge-name", g.name), el("span", "gauge-about", g.about))
      return b
    }))
  for (const b of gauges.children) {
    const on = b.dataset.value === set.raceGauge
    b.classList.toggle("on", on)
    b.setAttribute("aria-checked", String(on))
  }

  // settings page
  const kv = (box, rows) => { box.replaceChildren(); for (const [k, v] of rows) box.append(el("div", "k", k), el("div", "v", v)) }
  kv($("memcard"), [["Card", c.card], ["Folder", s.paths.memcard], ["GT4 save", c.save ? "Yes" : "Not yet"]])
  kv($("folders"), [["Install", s.paths.root], ["Game", s.paths.game], ["Settings", s.paths.settings]])

  tripleRender() // (triple.js)
  shellRender() // (shell.js)
  homeRender() // (home.js)
}

// The page's own texts, in a Mac's words (once)
let macWorded = false
function macWords() {
  if (macWorded) return
  macWorded = true
  const say = (t) => t.replaceAll("gt4pc.exe", "gt4pc").replaceAll("Windows' own", "the Mac's own").replaceAll("Match Windows", "Match macOS")
    .replace("Off, races draw as many pictures as your PC can.", "Off, there is less lag, and races draw up to Max FPS, or as many pictures as your Mac can with no cap. The screen still shows only its own rate.")
    .replaceAll("your PC", "your Mac").replaceAll("this PC", "this Mac")
  for (const a of ["tip", "help"]) for (const e of document.querySelectorAll(`[data-${a}]`)) e.dataset[a] = say(e.dataset[a])
  const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT)
  while (walk.nextNode()) if (say(walk.currentNode.data) !== walk.currentNode.data) walk.currentNode.data = say(walk.currentNode.data)
}

// 0.99.1 is the first release candidate of 1.0
const versionName = v => String(v).replace(/^0\.99\.(\d+)$/, "1.0 RC$1")
function renderUpdate() {
  const u = update
  $("v-installed").textContent = versionName((u && u.installed) || (state && state.version) || "-")
  $("v-latest").textContent = (u && u.latest) || "-"
  shellRender()
  const us = $("update-state")
  if (!u || !u.latest) { us.textContent = ""; us.className = "update-state" }
  else if (u.available) {
    // Linux: no patch to install from here (it is the Windows install's), the release page has the Linux package
    us.textContent = state && state.platform === "linux" ? `Version ${u.latest} is available: download GT4-ReGPU-Linux from the release page and unpack it over this folder.`
      : state && state.platform === "mac" && !u.hasPatch ? `Version ${u.latest} is out, but it has no Mac version yet.` : `Version ${u.latest} is available.`
    if (u.hasPatch && state && state.checks.running) us.textContent += " The game is running: close it to install."
    us.className = "update-state new"
  }
  else { us.textContent = "You're on the latest version."; us.className = "update-state ok" }
  block($("update-apply"), !(u && u.available) ? "You have the latest version." : !u.hasPatch ? state && state.platform === "mac" ? "This version has no Mac version yet." : "This version has no patch to install from here. Get it from the release page." : state && state.checks.running && CLOSE_GAME)
  $("update-apply").textContent = u && u.patchBytes ? `Download & install (${size(u.patchBytes)})` : "Download & install"
  if (at("update")) $("side-title").textContent = u && u.name ? u.name : "Release notes"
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
const stickDeadzoneStart = 15 // where the sliders start when the custom deadzones are turned on
function change(patch) {
  Object.assign(state.settings, patch)
  Object.assign(unsaved, patch)
  render()
  clearTimeout(saveTimer)
  // (saveTimer stays set until the save is answered: the 5 s refresh leaves the settings alone meanwhile, or it
  // put the old value back, as the FM2 launcher found on Linux)
  saveTimer = setTimeout(() => guarded(async () => { try { state = await call("save", { settings: state.settings, shown: state.shown }); render() } finally { saveTimer = 0 } }), 250)
}
$("resolution").onchange = (e) => change({ resolution: e.target.value })
$("aspect").onchange = (e) => change({ aspect: e.target.value })
$("renderScale").onchange = (e) => change({ renderScale: +e.target.value })
$("carDetail").onchange = (e) => change({ carDetail: e.target.value })
$("maxFps").onchange = (e) => change({ maxFps: +e.target.value })
$("menuFps").onchange = (e) => change({ menuFps: +e.target.value })
$("physicsHz").onchange = (e) => change({ physicsHz: +e.target.value })
$("raceGauge").onclick = (e) => { const b = e.target.closest("button"); if (b) change({ raceGauge: b.dataset.value }) }
$("gridCars").onchange = (e) => change({ gridCars: +e.target.value })
$("lapMultiplier").onchange = (e) => change({ lapMultiplier: +e.target.value })
$("startType").onchange = (e) => change({ startType: e.target.value })
$("aiDrivers").onchange = (e) => change({ aiDrivers: e.target.value })
$("aiStrength").onchange = (e) => change({ aiStrength: +e.target.value })
$("padLayout").onchange = (e) => change({ padLayout: e.target.value })
$("drivingAids").onchange = (e) => change({ drivingAids: e.target.value })
$("stickDeadzones").onclick = () => {
  const s = state.settings, v = s.stickDeadzoneLeft >= 0 || s.stickDeadzoneRight >= 0 ? -1 : stickDeadzoneStart
  change({ stickDeadzoneLeft: v, stickDeadzoneRight: v })
}
for (const k of ["stickDeadzoneLeft", "stickDeadzoneRight"]) $(k).oninput = (e) => change({ [k]: +e.target.value })
$("display").onchange = (e) => change({ fullscreen: e.target.value === "1" })
for (const k of ["vsync", "frameInterpolation", "clarity", "rtReflections", "rtCarShadows", "texturePacks", "deflicker", "perfOverlay", "sharpUi", "clearSound", "triggerEffects", "controllerBackground", "lookCamera", "showroomRotate", "gt3Camera", "chaseCamera", "skipMissionWait", "coop", "vspec", "ultrawide", "ffbInvert", "tonemap", "oldRenderer", "telemetry", "discordStatus", "legacySpecII", "useSpecIIImage", "specIISounds", "specIIEventChanges"]) $(k).onclick = () => change({ [k]: !state.settings[k] })
$("telemetryFormat").onchange = (e) => change({ telemetryFormat: e.target.value })
$("telemetryTarget").onchange = (e) => change({ telemetryTarget: e.target.value })

// ---- the Z-tune page's features (evo_features.js; gt4.ini evo_off lists those turned off)

// what the game's own short lines leave out (its menus have no room for more)
const EVO_MORE = {
  shown_power: "GT4 prints ---- for the power and torque of some cars. This shows the real figures on every car's sheet.",
  vauxhall: "Adds a Vauxhall dealership with six cars to the British showroom.",
  plain_ford_gt: "The Ford GT without its racing stripes, sold beside the striped one at the dealer's and there to pick in Arcade mode.",
  superchargers: "Superchargers in the tune shop for 110 road cars, most of which GT4 sells neither a turbo nor a supercharger for.",
  title_logo: "Shows the Z-tune logo under the Gran Turismo 4 logo on the title screen.",
  quick_menu: "Press Select in GT Mode to jump straight to the garage, the dealers, GT Auto, the used car lots, the licences and more.",
  l1r1_jump: "L1 and R1 move 10 lines at a time in long lists, and 10 steps at a time on sliders.",
  map_shortcuts: "On the world map L2 goes to GT Auto and R2 to the Tuner Village, beside GT4's own L1 for Home and R1 for your car's maker.",
  makers_az: "The garage lists its makers in alphabetical order.",
  engine_names: "The engine's name on a car's spec sheet and in the descriptions.",
  home_week: "Shows the number of the week after the days on the Home page. Used cars and sales change with the weeks.",
  home_car: "Shows the power, weight and engine of the car you are in, under the garage door on the Home page.",
  prize_car: "Shows the car an event gives on the event's page, before you enter.",
  prize_paint: "Shows the name of the prize car's paint on the prize screen.",
  best_points: "Shows the most A-spec points you have won in an event, on the event's page.",
  licence_times: "Shows your best time of each test on the licence pages.",
  licence_prizes: "Shows the prize cars in the licence hall and the missions, before you have won them.",
  next_prizes: "Shows the next prize car and the next course you can open, in Game Status.",
  cars_owned_count: "Game Status counts the different cars you own out of all there are, for example 3 cars (3 of 721).",
  confirm_theater: "Asks before the Replay Theater opens, so that a wrong press doesn't take you there.",
  arcade_laps: "Up to 99 laps in Arcade and 2 Player races, where GT4 stops at 50. Set in the game's Options.",
  modern_pad: "Accelerate with R2 and brake with L2, shift up with Cross and down with Square. A button layout you set up yourself, or chose on the launcher's Controls page, stays as it is.",
  synth: "Make your own races: the course, laps, difficulty, rivals and number of cars.",
  champ: "Make your own championships: the courses, entry rules, length and difficulty. They are saved, and winning one wins a prize car.",
  awd: "All-wheel drive for two-wheel-drive road cars, 25,000 Cr. in the tune shop.",
  endurance_20: "Endurance events open once 20% of the game is done.",
}
const GAUGE_TIPS = {
  original: "Gran Turismo 4's own digital readout: the speed, the gear and a bar for the revs.",
  sweep: "A digital dash of the nineties: the revs are a bar, without a needle.",
  arc: "GT4's own blue blocks for the revs, bent round the gear.",
  heritage: "A painted dial, as in classic sports cars, with the speed on a drum counter.",
  ring: "The gear, large, with a thin line for the revs round it.",
}
const keysOf = (list) => (list || "").split(",").map((k) => k.trim()).filter(Boolean)
const evoOffAtFirst = () => EVO_FEATURES.filter((f) => f.offAtFirst).map((f) => f.key)
// the features that are off: those turned off, and those off at first (evo_on lists the ones turned on)
const evoOffSet = (set) => { const on = keysOf(set.evoOn); return new Set([...keysOf(set.evoOff), ...evoOffAtFirst().filter((k) => !on.includes(k))]) }
const evoSet = (off) => { const first = evoOffAtFirst(); change({ evoOff: [...off].filter((k) => !first.includes(k)).join(","), evoOn: first.filter((k) => !off.has(k)).join(",") }) }
// Z-tune's pages: which groups each has, in how many columns, and whether what a feature does is on its row (else in the help below)
const EVO_PAGES = [
  { at: "rules", name: "GT Mode rules", about: "Licences, entry rules, prices and prizes", groups: ["GT Mode rules"], cols: 2, full: true },
  { at: "cars", name: "Cars and parts", about: "The dealers, the tune shop and GT Auto", groups: ["Cars and parts", "GT Auto"], cols: 3 },
  { at: "menus", name: "Menus", about: "Shortcuts, and what the game's pages show", groups: ["Menus"], cols: 3 },
  { at: "races", name: "Races", about: "Races of your own and damage", groups: null, cols: 2, full: true }, // (and any other group)
]
const evoOf = (page) => EVO_FEATURES.filter((f) => page.groups ? page.groups.includes(f.group) : !EVO_PAGES.some((p) => p.groups && p.groups.includes(f.group)))
// a feature's row: its name alone, or full, with what it does
function evoRow(f, full) {
  const row = el("div", "toggle-row evo-row")
  row.dataset.tip = EVO_MORE[f.key] || f.about
  const text = el("div")
  text.append(el("div", "toggle-title", f.name))
  if (full && f.about) text.append(el("div", "toggle-sub", f.about))
  const sw = el("button", "switch")
  sw.setAttribute("role", "switch")
  sw.dataset.evo = f.key
  sw.onclick = () => {
    const off = evoOffSet(state.settings)
    if (off.has(f.key)) off.delete(f.key); else off.add(f.key)
    evoSet(off)
  }
  row.append(text, sw)
  return row
}
// A feature's own option, below it: off unless it is turned on here (All on leaves it alone)
function subRow(full, title, about, data, press) {
  const row = el("div", "toggle-row evo-row")
  row.dataset.tip = about
  const text = el("div")
  text.append(el("div", "toggle-title", title))
  if (full) text.append(el("div", "toggle-sub", about))
  const sw = el("button", "switch")
  sw.setAttribute("role", "switch")
  sw.dataset[data] = ""
  sw.onclick = press
  row.append(text, sw)
  return row
}
const damageDrivingRow = (full) => subRow(full, "Damage affects driving",
  "A damaged car is slower and harder to steer, and cars bounce less when they hit. Never in licences, time trials and LAN races.",
  "damageDriving", () => change({ damageDriving: !state.settings.damageDriving }))
const mirrorsOn = (set) => ["on", "follow"].includes(set.cockpitMirrors)
const cockpitMirrorsRow = (full) => subRow(full, "Working mirrors",
  "The mirrors in the cockpit view show the road behind you. This lowers the frame rate, so leave it off on a slower PC.",
  "cockpitMirrors", () => change({ cockpitMirrors: mirrorsOn(state.settings) ? "off" : "on" }))
// The cockpit view's 3D interiors: a download of their own (Downloads.cs), its button here, under the cockpit view
let interiors = null, interiorsAt = null // (the state; how far a download is, 0 to 1)
function interiorsRow(full) {
  const row = el("div", "toggle-row evo-row"), text = el("div"), b = el("button", "ghost small")
  text.append(el("div", "toggle-title", "3D interiors"))
  if (full) text.append(el("div", "toggle-sub"))
  b.dataset.interiors = ""
  b.onclick = () => guarded(interiorsPress)
  row.append(text, b)
  return row
}
async function interiorsPress() {
  if (interiorsAt !== null) { change({ wantInteriors: false }); return call("interiors.stop") }
  const mb = Math.round(interiors.bytes / 1048576)
  if (interiors.current) {
    if (!await confirmBox("Remove the 3D interiors?", `This frees ${mb} MB. The cockpit view then shows only a steering wheel and dials. You can download them again.`, "Remove")) return
    interiors = await call("interiors.remove")
    change({ wantInteriors: false })
    return renderInteriors()
  }
  interiorsAsked = true
  change({ wantInteriors: true })
  return interiorsGet()
}
async function interiorsGet() {
  interiorsAt = 0
  renderInteriors()
  try {
    const r = await call("interiors.get")
    interiors = r.state
    if (r.done) toast("The 3D interiors are ready", true)
  } finally {
    interiorsAt = null
    renderInteriors()
  }
}
// They come with Z-tune by themselves, unless the player said no (Stop, Remove): once for each run of the launcher. Without a
// connection nothing is said; the next start tries again, and goes on from what had arrived.
let interiorsAsked = false
function interiorsAuto() {
  const s = state && state.settings
  if (interiorsAsked || !interiors || interiors.current || interiorsAt !== null || firstTime() || !s.vspec || !s.wantInteriors || !state.checks.exe || !state.checks.disc || evoOffSet(s).has("cockpits")) return
  interiorsAsked = true
  toast(`Downloading the 3D interiors for the cockpit view (${Math.round(interiors.bytes / 1048576)} MB). You can play meanwhile. To stop it, open Z-tune, then Races.`, true)
  interiorsGet().catch(() => {})
}
events.interiors = (d) => { if (interiorsAt !== null) { interiorsAt = d.p; renderInteriors() } }
function renderInteriors() {
  if (!interiors) return
  interiorsAuto()
  if (at("home")) homeRender()
  const mb = Math.round(interiors.bytes / 1048576), going = interiorsAt !== null
  const about = going ? `Downloading ${Math.round(interiorsAt * mb)} of ${mb} MB. You can leave this page.`
    : interiors.current ? "Every car has its own dashboard, seats and doors in the cockpit view."
    : interiors.installed ? "Newer interiors are ready to download."
    : "Every car's own dashboard, seats and doors. Without them, the cockpit view shows a steering wheel and dials."
  for (const b of document.querySelectorAll("[data-interiors]")) {
    const row = b.closest(".evo-row"), sub = row.querySelector(".toggle-sub")
    b.textContent = going ? `Stop (${Math.round(interiorsAt * 100)}%)` : interiors.current ? "Remove" : interiors.installed ? `Update (${mb} MB)` : `Download (${mb} MB)`
    b.setAttribute("aria-label", `3D interiors: ${b.textContent}`)
    row.dataset.tip = about
    const s = state.settings
    block(b, !going && !interiors.current && (!s.vspec ? NEED_ZTUNE : evoOffSet(s).has("cockpits") && "This is part of Cockpit view. Turn Cockpit view on first."))
    if (sub) sub.textContent = about
  }
}
// the groups, each saying how many of its features are on, with one button for all of them
function evoRows() {
  if ($("evo-cards").childElementCount) return
  for (const page of EVO_PAGES) {
    const box = document.querySelector(`[data-evo-page="${page.at}"]`), all = evoOf(page)
    const card = el("button", "cardrow"), text = el("span", "", page.name), sum = el("b", "evo-count")
    card.dataset.go = "ztune/" + page.at
    card.dataset.tip = `${page.name}: ${page.about}.`
    text.append(el("small", "", page.about))
    sum.dataset.evoSum = page.at
    card.append(text, sum)
    $("evo-cards").append(card)
    for (const group of [...new Set(all.map((f) => f.group))]) {
      const keys = all.filter((f) => f.group === group)
      const sec = el("div", "evo-group")
      const head = el("div", "evo-group-head")
      const b = el("button", "ghost small")
      b.dataset.evoGroup = group
      b.dataset.tip = `Turns all of ${group} on or off with one press. You can still change each one after.`
      b.onclick = () => evoAll(keys)
      const count = el("b", "evo-count")
      count.dataset.evoCount = group
      head.append(el("span", "", group), count, b)
      const rows = el("div", "evo-rows c" + page.cols)
      rows.dataset.cols = page.cols
      for (const f of keys) {
        rows.append(evoRow(f, page.full))
        if (f.key === "car_damage") rows.append(damageDrivingRow(page.full))
        if (f.key === "cockpits") rows.append(interiorsRow(page.full), cockpitMirrorsRow(page.full))
      }
      while (rows.childElementCount % page.cols) rows.append(el("div", "evo-row evo-none"))
      sec.append(head, rows)
      box.append(sec)
    }
  }
  guarded(async () => { interiors = await call("interiors.state"); renderInteriors() })
}
// everything on, or off if it is on already
function evoAll(features) {
  const off = evoOffSet(state.settings), on = features.some((f) => off.has(f.key))
  for (const f of features) if (on) off.delete(f.key); else off.add(f.key)
  evoSet(off)
}
function renderEvo(set) {
  evoRows()
  const off = evoOffSet(set)
  for (const sw of document.querySelectorAll("[data-evo]")) {
    sw.classList.toggle("on", set.vspec && !off.has(sw.dataset.evo))
    block(sw, !set.vspec && NEED_ZTUNE)
    if (sw.dataset.evo === "modern_pad" && set.vspec && set.padLayout && set.padLayout !== "auto") { // (a layout chosen goes before it)
      sw.classList.toggle("on", set.padLayout === "modern")
      block(sw, "Your buttons are set in Controls, which goes before this. Choose Modern or another layout there.")
    }
  }
  for (const sw of document.querySelectorAll("[data-damage-driving]")) {
    const damage = set.vspec && !off.has("car_damage")
    sw.classList.toggle("on", damage && set.damageDriving)
    block(sw, !set.vspec ? NEED_ZTUNE : !damage && "This is part of Car damage. Turn Car damage on first.")
  }
  for (const sw of document.querySelectorAll("[data-cockpit-mirrors]")) {
    const cockpit = set.vspec && !off.has("cockpits")
    sw.classList.toggle("on", cockpit && mirrorsOn(set))
    block(sw, !set.vspec ? NEED_ZTUNE : !cockpit && "This is part of Cockpit view. Turn Cockpit view on first.")
  }
  renderInteriors()
  for (const e of document.querySelectorAll(".evo-on")) e.hidden = !set.vspec // (its features are there while it is on)
  const say = (count, b, features, all) => {
    const on = set.vspec ? features.filter((f) => !off.has(f.key)).length : 0
    count.textContent = on === features.length ? `All ${on} on` : on ? `${on} of ${features.length} on` : "All off"
    count.classList.toggle("some", on > 0)
    b.textContent = on === features.length ? "Turn all off" : "Turn all on"
    block(b, !set.vspec && NEED_ZTUNE)
    b.setAttribute("aria-label", `${all}: ${b.textContent}`)
  }
  for (const b of document.querySelectorAll("[data-evo-group]")) say(b.previousElementSibling, b, EVO_FEATURES.filter((f) => f.group === b.dataset.evoGroup), b.dataset.evoGroup)
  say($("evo-count"), $("evo-all"), EVO_FEATURES, "Every feature")
  for (const page of EVO_PAGES) {
    const all = evoOf(page), on = all.filter((f) => !off.has(f.key)).length
    document.querySelector(`[data-evo-sum="${page.at}"]`).textContent = on === all.length ? `All ${on} on` : on ? `${on} of ${all.length} on` : "All off"
  }
  const image = !!(spec && spec.disc)
  $("useSpecIIImage").classList.toggle("on", set.vspec && set.useSpecIIImage && image)
  const noImage = !set.vspec ? NEED_ZTUNE : !image && "This reads your own Spec II 1.10 disc image. Choose it first, on this page."
  block($("useSpecIIImage"), noImage)
  for (const k of ["specIISounds", "specIIEventChanges"]) {
    $(k).classList.toggle("on", set.vspec && set.useSpecIIImage && image && set[k])
    block($(k), noImage || !set.useSpecIIImage && "Turn on the Spec II disc image first.")
  }
  $("specii-parts").hidden = !set.vspec || !set.useSpecIIImage || !image
  $("evo-image-sub").textContent = !set.vspec ? "Turn Z-tune on first" : image ? `Reads ${spec.discName}` : "Choose your Spec II 1.10 disc image first"
}
$("evo-all").onclick = () => evoAll(EVO_FEATURES)
$("evo-story-count").textContent = EVO_FEATURES.length
$("evo-story-open").onclick = () => openLayer($("evo-story"))
$("evo-story-close").onclick = () => closeLayer()

// the randomizer's seed: typed, or eight letters and digits that are hard to mix up
function newSeed() {
  const from = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789" // (32 of them: each as likely as the next)
  const s = Array.from(crypto.getRandomValues(new Uint8Array(8)), (n) => from[n % 32]).join("")
  return s.slice(0, 4) + "-" + s.slice(4)
}
for (const k of ["randomPrizes", "randomTracks"]) $(k).onclick = () => {
  const s = state.settings
  change({ [k]: !s[k], randomSeed: s.randomSeed || newSeed() })
}
$("randomSeed").oninput = (e) => change({ randomSeed: e.target.value })
$("randomSeed").onblur = () => { if (!state.settings.randomSeed.trim()) change({ randomSeed: newSeed() }); else render() }
$("seed-new").onclick = () => change({ randomSeed: newSeed() })

// ---- wheel page

let wheels = null // the devices gt4pc --wheel-watch sees (wheelmap.js)
function renderWheel() {
  if (!state) return // the first state is still on its way (render() draws this page again then)
  const set = state.settings
  const devs = (wheels && wheels.devices) || []
  const items = [{ value: "auto", name: "Auto (the first wheel)" }, { value: "off", name: "Off (no wheel)" }]
  for (const d of devs) items.push({ value: d.name, name: d.name + (d.forceFeedback ? "" : " (no force feedback)") })
  if (!items.some((i) => i.value === set.wheel)) items.push({ value: set.wheel, name: set.wheel })
  fill($("wheel"), items, set.wheel)
  // as the game picks (src/host/wheel.cpp Open): a wheel with force feedback, any wheel, anything with force feedback
  const auto = devs.find((d) => d.wheel && d.forceFeedback) || devs.find((d) => d.wheel) || devs.find((d) => d.forceFeedback)
  $("wheel-note").textContent = !wheels ? "Looking for wheels…"
    : set.wheel === "off" ? "Off: the game sees no wheel."
    : !devs.length ? "No wheel or game controller found. Plug the wheel in: this page picks it up within a couple of seconds."
    : set.wheel === "auto" ? (auto ? `Uses ${auto.name}.` : "None of the controllers found is a wheel.")
    : devs.some((d) => d.name.toLowerCase().includes(set.wheel.toLowerCase())) ? `Uses ${set.wheel}.` : `${set.wheel} isn't plugged in.`
  const sliders = { wheelRotation: (v) => v + "°", wheelDeadzone: (v) => v + " %", ffbGain: (v) => v + " %", ffbConstant: (v) => v + " %", ffbDamper: (v) => v + " %", ffbSpring: (v) => v + " %" }
  for (const [k, fmt] of Object.entries(sliders)) {
    if (document.activeElement !== $(k)) $(k).value = set[k]
    $(k + "-v").textContent = fmt(set[k])
  }
  if (typeof wmRender === "function") wmRender()
  if (typeof wheelSync === "function") wheelSync()
}
$("wheel").onchange = (e) => change({ wheel: e.target.value })
for (const k of ["wheelRotation", "wheelDeadzone", "ffbGain", "ffbConstant", "ffbDamper", "ffbSpring"]) $(k).oninput = (e) => change({ [k]: +e.target.value })

// ---- actions

$("launch").onclick = () => guarded(async () => {
  const status = $("status")
  $("launch").disabled = true
  status.className = "status"
  status.textContent = "Starting…"
  try {
    clearTimeout(saveTimer); saveTimer = 0
    await call("launch", { settings: state.settings, shown: state.shown })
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

// ---- report a bug

async function loadReport() {
  const r = await call("report.preview")
  const s = r.system
  $("bug-system").textContent = "Also sent: " + ["the game version", s.os, s.gpu, s.driver && "driver " + s.driver].filter(Boolean).join(", ") + "."
  const log = r.log
  // the end matters most (where it went wrong); the whole log (up to 4 MB) is sent
  $("log-preview").textContent = log ? (log.length > 60000 ? "…\n" + log.slice(-60000) : log) : "No gt4.log yet: it's written when the game runs."
  if (log) $("log-preview").scrollTop = $("log-preview").scrollHeight
}
$("bug-log").onclick = () => $("bug-log").classList.toggle("on")
$("bug-send").onclick = () => guarded(async () => {
  $("bug-send").disabled = true
  $("bug-status").className = "status"
  $("bug-status").textContent = "Sending…"
  try {
    const id = await call("report.send", { title: $("bug-title").value, description: $("bug-text").value, contact: $("bug-contact").value, withLog: $("bug-log").classList.contains("on") })
    $("bug-title").value = $("bug-text").value = ""
    $("bug-status").className = "status done"
    $("bug-status").textContent = `Sent: report ${id}. Thanks!`
    toast("Report sent. Thanks!", true)
  } catch (e) {
    $("bug-status").textContent = ""
    throw e
  } finally {
    $("bug-send").disabled = false
  }
})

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
    $("update-check").disabled = $("update-apply").disabled = false
    $("progress").classList.remove("on")
  }
})
function onProgress(d) {
  $("progress").querySelector(".bar").style.width = Math.round(d.p * 100) + "%"
  $("update-status").textContent = d.text
}

async function refresh() {
  await guarded(async () => { state = await call("state"); render(); renderUpdate(); afterState() })
}


// ---- mods: files in place of the disc's (Mods.cs; docs/MODS.md)

let mods = null
let modsBusy = false
async function loadMods() {
  await guarded(async () => {
    const now = await call("mods.state")
    if (modsBusy || JSON.stringify(now) === JSON.stringify(mods)) return // (the page asks again every few seconds)
    mods = now
    renderMods()
  })
}
// How the last install went (kind: "done", "error"), until the next one or another tab.
let modsSaid = ["", ""]
function modsSay(text, kind) {
  modsSaid = [text, kind || ""]
  if (mods) modsStatus()
}
function modsStatus() {
  const [text, kind] = modsSaid[0] ? modsSaid
    : mods.running ? ["The game is running: close it to add, switch or remove mods.", ""]
    : mods.disc ? ["", ""] : ["Pick your disc image under Options, Disc first: its list of files tells where a mod's files go.", ""]
  $("mods-status").textContent = text
  $("mods-status").className = "status " + kind
}
const modsWait = () => mods.running ? CLOSE_GAME : modsBusy && "A mod is being installed. Wait until it is done."
function renderMods() {
  const list = $("mod-list"), stop = modsWait()
  list.replaceChildren()
  if (!mods.mods.length) list.append(el("div", "empty", "No mods installed. Add zip or files… installs one."))
  for (const m of mods.mods) {
    const it = el("div", "item" + (m.on ? "" : " off"))
    const main = el("div", "main")
    const title = el("div", "title", m.title)
    const facts = [m.author && "by " + m.author, m.version && "version " + m.version, (m.files || !(m.adds.length || m.switches)) && `${m.files} file${m.files === 1 ? "" : "s"}`, size(m.bytes)].filter(Boolean).join(" · ")
    main.append(title, el("div", "meta", facts))
    if (m.about) main.append(el("div", "meta", m.about))
    if (m.adds.length) main.append(el("div", "meta", "Adds " + m.adds.map((a) => ({ car: "the car ", maker: "the maker ", rim: "the rim ", course: "the track " })[a.kind] + a.name).join(", ") + "."))
    if (m.beaten) main.append(el("div", "meta", `${m.beaten === m.files ? "Not used" : `${m.beaten} of its files not used`}: ${m.by} changes the same ${m.beaten === 1 ? "file" : "files"}.`))
    if (m.on && m.clashes && m.clashes.length) main.append(el("div", "meta bad", `Can't be used together with ${m.clashes.map((c) => c.title).join(", ")}: switch one of them off.`))
    const options = el("button", "ghost small", "Options")
    options.onclick = () => moduleOpen(() => installedMod(m.name))
    const sw = el("button", "switch" + (m.on ? " on" : ""))
    sw.setAttribute("role", "switch")
    sw.setAttribute("aria-checked", m.on)
    sw.setAttribute("aria-label", m.title)
    sw.dataset.tip = m.on ? "On. Switch it off to play without it; its files are kept." : "Off. Switch it on to use it from the next start."
    block(sw, stop)
    sw.onclick = () => modSwitch(m, !m.on)
    const del = el("button", "ghost small danger", "Remove")
    block(del, stop)
    del.onclick = () => guarded(async () => {
      if (!await confirmBox(`Remove ${m.title}?`, m.adds.some((a) => a.kind === "car") ? "Its files are deleted from the mods folder, and its cars leave the game. One that is in your garage stays there, with the looks of one of GT4's own cars until you install the mod again." : "Its files are deleted from the mods folder, and GT4's own come back. To use it again, install it again.", "Remove")) return
      mods = await call("mods.remove", { name: m.name })
      renderMods()
      toast(`${m.title} removed.`, true)
    })
    it.append(main, ...(m.switches ? [options] : []), sw, del)
    list.append(it)
  }
  $("mods-loose").hidden = !mods.loose
  $("mods-loose").textContent = mods.loose ? `${mods.loose} file${mods.loose === 1 ? " was" : "s were"} put straight into the mods folder by hand. GT4 uses ${mods.loose === 1 ? "it" : "them"} before any mod's; Open folder to take ${mods.loose === 1 ? "it" : "them"} out.` : ""
  for (const id of ["mods-files", "mods-folder"]) block($(id), stop || !mods.disc && "Choose your Gran Turismo 4 disc image first, under Options, Disc: its list of files tells where a mod's files go.")
  modsStatus()
  moduleRefresh()
}
// (one that can't be used with a mod that is on: that one goes off for it)
const modSwitch = (m, on) => guarded(async () => {
  const against = on ? m.clashes || [] : []
  if (against.length && !await confirmBox(`Use ${m.title} instead of ${against.map((c) => c.title).join(" and ")}?`, `They can't be used together. ${m.title} is switched on, and ${against.map((c) => c.title).join(" and ")} off.`, "Switch")) return
  for (const c of against) mods = await call("mods.set", { name: c.name, on: false })
  mods = await call("mods.set", { name: m.name, on })
  renderMods()
})
async function addMod(folder) {
  if (modsBusy || !mods) return
  modsBusy = true
  modsSaid = ["Installing…", ""]
  renderMods()
  try {
    let r = await call("mods.add", { folder })
    while (r && r.ask) {
      const q = r.ask
      let value = null
      if (q.kind === "place") value = await askBox(`Which ${q.name}?`, `GT4 has ${q.places.length} files named ${q.name}. Pick the one ${q.source ? q.source + "'s" : "yours"} takes the place of; the mod's page or read-me should say. Its other files go to the same folder where they can.`, "Use this one", { options: q.places.map((x) => ({ value: x, name: x })) })
      else if (q.kind === "name") value = await askBox("Name this mod", "These files are installed together as one mod. What is it called?", "Install", { input: q.name })
      else if (await confirmBox(`Replace ${q.name}?`, "A mod with this name is already installed. Its files are replaced by the new ones.", "Replace")) value = "yes"
      if (!value) { await call("mods.cancel"); r = null; break }
      r = await call("mods.answer", { kind: q.kind, file: q.file, value })
    }
    if (r) {
      const left = r.leftCount ? ` Left out, not files of GT4's: ${r.left.join(", ")}${r.leftCount > r.left.length ? ` and ${r.leftCount - r.left.length} more` : ""}.` : ""
      modsSaid = [`Installed ${r.installed.join(", ")}. Used from the next start.${left}${(r.warnings || []).map((w) => " " + w).join("")}`, "done"]
    } else modsSaid = ["", ""]
  } catch (e) { modsSaid = [e.message, "error"] }
  try { mods = await call("mods.state") } catch { }
  modsBusy = false
  renderMods()
}
$("mods-files").onclick = () => addMod(false)
$("mods-folder").onclick = () => addMod(true)
$("mods-guide").onclick = $("mods-make").onclick = (e) => guarded(() => call("url", e.currentTarget.dataset.url))

// ---- saves: the memory cards, one folder each in memcard; backups, imports and exports (Saves.cs)

let saves = null
let cardSel = null
async function loadSaves() {
  await guarded(async () => { saves = await call("saves.list"); state = await call("state"); render(); renderSaves() })
}
function selectedCard() { return saves && saves.cards.find((x) => x.name === cardSel) }
function specCard(x) { return !(state && state.platform !== "windows") && (x.specii || (x.speciiActive && !x.active)) && !x.gt4 } // (no Spec II on Linux)
const CHEATS = { "cheat-money": "money", "cheat-licenses": "licenses", "cheat-arcade": "arcade" }
function cheatsOn(x) { return !!x.cheats && Object.values(CHEATS).some((k) => x.cheats[k]) }
function when(d) { return d ? new Date(d).toLocaleString() : "never" }
// the "Playing" badge: which game plays the card
function playing(badge, x) {
  badge.hidden = !(x && (x.active || x.speciiActive))
  if (x) badge.textContent = x.active && x.speciiActive ? "Playing in both" : x.active ? "Playing" : "Playing in Spec II"
}

const cardNew = $("card-new")
const savedOn = (d) => "Saved " + d.toLocaleDateString(undefined, d.getFullYear() === new Date().getFullYear() ? { day: "numeric", month: "short" } : { month: "short", year: "numeric" })
function renderSaves() {
  const cs = saves.cards, running = saves.running
  if (!cs.some((x) => x.name === cardSel)) cardSel = (cs.find((x) => x.active) || cs[0] || {}).name || null
  const list = $("card-list"), here = list.contains(document.activeElement) && document.activeElement !== cardNew
  list.replaceChildren()
  for (const x of cs) {
    const it = el("button", "mc" + (x.name === cardSel ? " on" : "")), pic = el("span", "p"), tags = el("span", "tags")
    pic.append(newArt(`icons/card_${x.gt4 ? "gt4" : x.specii ? "specii" : "empty"}.svg`))
    if (x.active || x.speciiActive) tags.append(el("i", "", x.active && x.speciiActive ? "Playing in both" : x.active ? "Playing" : "In Spec II"))
    if (cheatsOn(x)) tags.append(el("i", "dim", "Cheats"))
    it.append(pic, tags, el("b", "", x.name), el("small", "", x.lastSaved ? savedOn(new Date(x.lastSaved)) : "Empty"))
    it.dataset.help = `${x.name}: ${x.active || specCard(x) && x.speciiActive ? "The card being played" : specCard(x) ? saves.speciiInstalled ? "Play this card in Spec II" : "A Spec II save: it can be converted for Z-tune" : "Play this card"}`
    it.onclick = () => {
      cardSel = x.name
      renderSaves()
      const later = running ? " the next time the game starts" : ""
      // a Spec II card (a Spec II save and no GT4 one) is picked for Spec II, any other for GT4
      if (specCard(x)) { if (saves.speciiInstalled && !x.speciiActive) savesCall("saves.useSpecII", { name: x.name }, `Spec II plays the ${x.name} card${later}.`) }
      else if (!x.active) savesCall("saves.use", { name: x.name }, `Playing the ${x.name} card${later}.`)
    }
    list.append(it)
    if (here && x.name === cardSel) focusOn(it, true)
  }
  list.append(cardNew)

  const x = selectedCard()
  if (at("saves") || at("saves/backups")) $("side-title").textContent = x ? x.name : "Card"
  playing($("card-modal-active"), x)
  const info = $("card-info")
  info.replaceChildren()
  if (x) {
    const others = x.saves.length - (x.gt4 ? 1 : 0) - (x.specii ? 1 : 0)
    const holds = [x.gt4 && "GT4 save", x.specii && "Spec II save", others > 0 && `${others} other`].filter(Boolean).join(", ") || "Nothing yet"
    const rows = [["Holds", holds], ["Last saved", x.lastSaved ? new Date(x.lastSaved).toLocaleString(undefined, { day: "numeric", month: "short", year: "numeric", hour: "2-digit", minute: "2-digit" }) : "Never"]]
    if (x.bytes) rows.push(["Size", size(x.bytes)])
    for (const [k, v] of rows) info.append(el("div", "k", k), el("div", "v", v))
  }
  $("card-convert-box").hidden = !(x && x.specii)
  block($("card-convert"), running && CLOSE_GAME)
  const none = !x && "There is no memory card yet. Make one with New card, or start the game: it makes its own.", shut = running && CLOSE_GAME
  for (const id of ["card-manage", "card-open"]) block($(id), none)
  block($("card-delete"), none || shut)
  for (const id of ["card-import", "card-import-folder"]) block($(id), shut)
  $("card-status").textContent = running ? "The game is running: close it to change, delete or restore cards. A card picked now is played next time." : ""

  for (const id in CHEATS) {
    const on = !!(x && x.cheats && x.cheats[CHEATS[id]])
    $(id).classList.toggle("on", on)
    $(id).setAttribute("aria-checked", on)
    block($(id), none)
  }

  $("card-modal-title").textContent = x ? x.name : "Card"
  for (const id of ["card-backup", "card-export"]) block($(id), none || !x.bytes && "This card is empty: there is nothing on it to keep.")
  for (const id of ["card-duplicate", "card-rename"]) block($(id), none || shut)
  block($("card-use-gt4"), none || x.active && "GT4 plays this card already.")
  $("card-use-specii").hidden = !saves.speciiInstalled
  block($("card-use-specii"), none || x.speciiActive && "Spec II plays this card already.")
  const noSave = none || !x.gt4 && "This card has no GT4 save yet."
  block($("card-export-psu"), noSave)
  block($("card-copy"), noSave || shut || cs.length < 2 && "There is no other card to copy it to. Make one with New card first.")
  $("card-modal-status").textContent = running ? "The game is running: close it to duplicate, rename or copy saves." : ""

  const bl = $("card-backups")
  bl.replaceChildren()
  if (!saves.backups.length) bl.append(el("div", "empty", "No backups yet. Manage… › Back up now makes one; deleting a card or restoring over it makes one too."))
  for (const b of saves.backups) {
    const it = el("div", "item")
    const main = el("div", "main")
    main.append(el("div", "title", b.card + (b.tag ? ` (${b.tag})` : "")), el("div", "meta", `${when(b.made)} · ${size(b.bytes)}`))
    const restore = el("button", "ghost small", "Restore")
    restore.dataset.tip = "Puts this backup back as the card it came from. That card's current contents are backed up first."
    block(restore, shut)
    restore.onclick = () => guarded(async () => {
      if (!await confirmBox(`Restore ${b.card}?`, `The ${b.card} card goes back to this backup from ${when(b.made)}. Its current contents are backed up first.`, "Restore")) return
      const r = await call("saves.restore", { file: b.file })
      saves = r.state; cardSel = r.name; renderSaves()
      toast(`${r.name} restored.`, true)
    })
    const del = el("button", "ghost small danger", "✕")
    del.dataset.tip = "Deletes this backup."
    del.onclick = () => guarded(async () => {
      if (!await confirmBox("Delete this backup?", `${b.card}, from ${when(b.made)}. It can't be undone.`, "Delete")) return
      saves = await call("saves.deleteBackup", { file: b.file }); renderSaves()
    })
    it.append(main, restore, del)
    bl.append(it)
  }
}
async function savesCall(cmd, args, done) {
  await guarded(async () => {
    const r = await call(cmd, args)
    if (r && r.cards) saves = r
    else if (r && r.state) { saves = r.state; if (r.name) cardSel = r.name }
    state = await call("state")
    render()
    renderSaves()
    const t = typeof done === "function" ? done(r) : done
    if (t) toast(t, true)
  })
}
for (const id in CHEATS) $(id).onclick = () => {
  const x = selectedCard(), key = CHEATS[id]
  if (!x) return
  return savesCall("saves.cheats", { name: x.name, cheats: { ...x.cheats, [key]: !(x.cheats && x.cheats[key]) } }, saves.running ? "Takes effect the next time the game starts." : "")
}
$("card-manage").onclick = () => openLayer($("card-modal"))
$("card-modal-close").onclick = () => closeLayer()
$("card-new").onclick = async () => {
  const name = await askBox("New memory card", "A name of up to 32 letters.", "Create", { input: "" })
  if (name) await savesCall("saves.create", { name }, `${name} made. Pick it in the list to play it.`)
}
$("card-use-gt4").onclick = () => savesCall("saves.use", { name: cardSel }, `GT4 plays the ${cardSel} card${saves.running ? " the next time it starts" : ""}.`)
$("card-use-specii").onclick = () => savesCall("saves.useSpecII", { name: cardSel }, `Spec II plays the ${cardSel} card${saves.running ? " the next time it starts" : ""}.`)
$("card-backup").onclick = () => savesCall("saves.backup", { name: cardSel }, `${cardSel} backed up.`)
$("card-duplicate").onclick = async () => {
  const newName = await askBox(`Duplicate ${cardSel}`, "The copy's name. It gets everything on the card.", "Duplicate", { input: cardSel.slice(0, 28) + " 2" })
  if (newName) await savesCall("saves.duplicate", { name: cardSel, newName }, `${newName} made.`)
}
$("card-rename").onclick = async () => {
  const newName = await askBox(`Rename ${cardSel}`, "The new name. The save on it keeps working.", "Rename", { input: cardSel })
  if (newName && newName !== cardSel) await savesCall("saves.rename", { name: cardSel, newName }, `Renamed to ${newName}.`)
}
$("card-export").onclick = () => guarded(async () => { if (await call("saves.export", { name: cardSel })) toast("Card exported.", true) })
$("card-export-psu").onclick = () => guarded(async () => { if (await call("saves.exportPsu", { name: cardSel })) toast("GT4 save exported.", true) })
$("card-copy").onclick = async () => {
  const others = saves.cards.filter((x) => x.name !== cardSel).map((x) => ({ value: x.name, name: x.name + (x.gt4 ? " (has a GT4 save: backed up, then replaced)" : "") }))
  const into = await askBox(`Copy ${cardSel}'s GT4 save`, "Onto which card? Its own GT4 save, if it has one, is backed up first and then replaced.", "Copy", { options: others })
  if (into) await savesCall("saves.copy", { from: cardSel, into }, `GT4 save copied to ${into}.`)
}
const imported = (r) => `Imported as ${r.name}. Pick it in the list to play it.`
async function importCard(cmd) {
  let made = null
  const specii = () => { const x = made && saves.cards.find((c) => c.name === made.name); return !!x && x.specii && !x.gt4 }
  await savesCall(cmd, {}, (r) => { made = r; return r && !specii() ? imported(r) : null })
  if (specii() && await confirmBox("This is a Spec II save", "Convert it for Z-tune now? That makes a new GT4 card with your career in it. The imported card stays as it is.", "Convert")) convertCard()
}
$("card-import").onclick = () => importCard("saves.import")
$("card-import-folder").onclick = () => importCard("saves.importFolder")

// A Spec II save made into a GT4 one for Z-tune, on a new card (Saves.ConvertSpecII), and what came of it
let converted = null
async function convertCard() {
  const b = $("card-convert"), from = cardSel
  if (b.disabled) return
  b.disabled = true
  b.textContent = "Converting…"
  try {
    const r = await call("saves.convertSpecII", { name: from })
    saves = r.state; cardSel = r.name; converted = r
    renderSaves()
    showConverted(r)
  } catch (e) {
    toast(e.message)
  } finally {
    b.disabled = false
    b.textContent = "Convert for Z-tune"
  }
}
function showConverted(r) {
  const s = r.summary, n = (v) => Number(v).toLocaleString("en-US")
  $("convert-title").textContent = `Converted: ${r.name}`
  const info = $("convert-info")
  info.replaceChildren()
  for (const [k, v] of [["Driving", s.car || (s.carKey == null ? "No car" : "")], ["Credits", n(s.credits)], ["Cars in the garage", n(s.cars)], ["Days", n(s.days)], ["Licence tests passed", n(s.licencesPassed)], ["Races won", n(s.racesWon)], ["A-spec points", n(s.aSpecPointsZTune)], ["Lap records", n(s.lapRecords)]])
    if (v) info.append(el("div", "k", k), el("div", "v", v))
  const needs = [r.needsZtune && "Turn Z-tune on to play this card: some of its cars, parts and events are Z-tune's.",
    r.needsDisc && "Some of its cars, parts or wheels are read from your own Spec II 1.10 disc image. Choose it, then convert the Spec II card again, so nothing is swapped for Z-tune's nearest."].filter(Boolean)
  $("convert-needs").hidden = !needs.length
  $("convert-needs-text").textContent = needs.join(" ")
  $("convert-disc").hidden = !r.needsDisc
  const list = $("convert-notes")
  list.replaceChildren()
  $("convert-notes-head").hidden = !r.notes.length
  // what the player can do about something first, then what is gone, then what is only different
  for (const kind of ["do", "lost", "changed"])
    for (const x of r.notes.filter((v) => v.kind === kind)) {
      const main = el("div", "main"), it = el("div", "item"), more = x.items.length - 3
      main.append(el("div", "meta", x.count > 1 ? `${x.text} (${n(x.count)})` : x.text))
      if (x.items.length) main.append(el("div", "names", x.items.slice(0, more > 1 ? 3 : 4).join(", ") + (more > 1 ? `, and ${n(more)} more` : "")))
      it.append(main)
      list.append(it)
    }
  openLayer($("convert-box"), $(r.needsDisc ? "convert-disc" : "convert-play"))
}
$("card-convert").onclick = () => convertCard()
$("convert-close").onclick = () => closeLayer()
$("convert-play").onclick = async () => {
  closeLayer($("convert-box"))
  await savesCall("saves.use", { name: converted.name }, `Playing the ${converted.name} card${saves.running ? " the next time the game starts" : ""}.`)
}
$("convert-disc").onclick = () => { closeLayer($("convert-box")); go("ztune/specii") }
$("card-open").onclick = () => guarded(() => call("saves.open", { name: cardSel }))
$("card-backups-open").onclick = () => guarded(() => call("saves.open", {}))
$("card-delete").onclick = async () => {
  if (!await confirmBox("Are you sure you want to delete this card?", `${cardSel}: everything on it is deleted. A backup is made first, so you can restore it from the Backups list.`, "Delete")) return
  closeLayer($("card-modal")) // (it would go on with the next card, Delete and all)
  await savesCall("saves.delete", { name: cardSel }, "Deleted (a backup was kept).")
}

// ---- the soundtrack, on the Sound page: the disc's own, or the European disc's (gt4.ini soundtrack and europe_disc)

function renderEurope(set) {
  const c = state.checks
  fill($("soundtrack"), [{ value: "usa", name: "USA (your disc)" }, { value: "europe", name: "Europe" }], set.soundtrack)
  $("europe-field").hidden = set.soundtrack !== "europe"
  $("europe-disc").textContent = c.europeDiscName || "None chosen"
  $("europe-disc").classList.toggle("missing", !c.europeDisc)
  $("europe-pick").textContent = c.europeDiscName ? "Change…" : "Choose…"
  const gone = set.soundtrack === "europe" && !c.europeDisc
  $("europe-status").textContent = gone ? "That disc image isn't there any more, so the American music plays. Choose it again." : ""
  $("europe-status").className = "status" + (gone ? " error" : "")
}
async function pickEurope() {
  try {
    state = await call("europe.pick")
    render()
  } catch (e) {
    render() // (the list goes back to what is set)
    $("europe-status").textContent = e.message
    $("europe-status").className = "status error"
  }
}
$("europe-pick").onclick = pickEurope
$("soundtrack").onchange = (e) => e.target.value === "europe" && !state.checks.europeDisc ? pickEurope() : change({ soundtrack: e.target.value })

// ---- the GT2 music pack, on the Enhancements page (Gt2Music.cs)

let gt2Busy = false
async function loadGt2() {
  await guarded(async () => renderGt2(await call("gt2.state")))
}
function renderGt2(m) {
  $("gt2-on").hidden = !m.installed
  $("gt2-disc").textContent = m.installed || m.incomplete ? m.disc : "Not installed"
  $("gt2-disc").classList.toggle("missing", !m.installed)
  $("gt2-pick").textContent = m.installed ? "Install again…" : "Choose and install…"
  $("gt2-remove").hidden = !m.installed && !m.incomplete
  if (m.incomplete) gt2Status("Some of the songs are missing from the music folder. Install them again.", "error")
}
function gt2Status(text, kind) {
  $("gt2-status").textContent = text
  $("gt2-status").className = "status" + (kind ? " " + kind : "")
}
async function gt2Task(cmd, doing, done) {
  if (gt2Busy) return
  gt2Busy = true
  for (const b of ["gt2-pick", "gt2-remove"]) $(b).disabled = true
  gt2Status(doing)
  try {
    const m = await call(cmd)
    gt2Status("")
    if (m) { renderGt2(m); gt2Status(done + (m.running ? " Restart the game to hear the change." : ""), "done") }
  } catch (e) {
    gt2Status(e.message, "error")
  } finally {
    gt2Busy = false
    for (const b of ["gt2-pick", "gt2-remove"]) $(b).disabled = false
  }
}
$("gt2-pick").onclick = () => gt2Task("gt2.install", "Choose your GT2 disc image…", "All nine GT2 songs are installed.")
$("gt2-remove").onclick = async () => {
  if (await confirmBox("Remove the GT2 music?", "GT4's menus go back to their own songs. You can install the GT2 songs again from your disc image at any time.", "Remove"))
    gt2Task("gt2.remove", "", "The GT2 songs are removed.")
}

// ---- Spec II: its own exe and disc image (SpecII.cs)

let spec = null
let specBusy = false // a disc check or download running: the page's buttons wait for it
async function loadSpecII() {
  await guarded(async () => { spec = await call("specii.state"); state = await call("state"); render(); renderSpecII() })
}
function renderSpecII() {
  const p = spec
  if (!p) return
  const running = p.running || (state && state.checks.running)
  $("sp-disc-name").textContent = p.discName || "None chosen"
  $("sp-disc-name").classList.toggle("missing", !p.disc)
  $("sp-disc-note").textContent = p.discChanged ? "That disc image was moved or changed since it was checked: choose it again."
    : p.disc ? "Checked: Spec II 1.10." : "Choose your own Spec II 1.10 disc image."
  $("sp-disc-pick").disabled = specBusy
  block($("sp-disc-pick"), running && CLOSE_GAME)
  const cl = $("sp-checklist")
  cl.replaceChildren()
  const item = (ok, text) => { const d = el("div", "check-item " + (ok ? "ok" : "bad")); d.append(el("span", "dot"), text); cl.append(d) }
  item(p.disc, p.disc ? `Disc image: ${p.discName}` : "Choose your Spec II 1.10 disc image")
  // the game itself: Play sets it up (game: ready, copy, download or none)
  const canPlay = p.game !== "none"
  item(canPlay, p.game === "ready" ? "Spec II's game is set up"
    : p.game === "copy" ? "Spec II's game is set up when you press Play"
    : p.game === "download" ? `Spec II's game downloads when you press Play${p.downloadBytes ? ` (${size(p.downloadBytes)})` : ""}`
    : !p.releaseKnown ? "Couldn't reach GitHub for Spec II's game: check your connection (tried again every minute)"
    : "Spec II's game isn't in a release yet")
  $("sp-launch").disabled = specBusy
  block($("sp-launch"), running ? "The game is running already." : !p.disc ? "Choose your own Spec II 1.10 disc image first, under Z-tune, Spec II content." : !canPlay && "Spec II's game isn't here yet. The list above says why.")
  $("sp-launch").textContent = running ? "Running" : "Play Spec II"
  // "Spec II started." stays while it runs; a launch error stays until the next try
  if (!running && $("sp-status").classList.contains("done") && !$("sp-launch").disabled && !$("sp-launch").dataset.why) { $("sp-status").textContent = ""; $("sp-status").className = "status" }
  block($("sp-log"), !p.log && "There is no log yet: Spec II writes it when it runs.")
  if (state) renderEvo(state.settings)
}
function onSpecIIProgress(d) {
  $("sp-progress").querySelector(".bar").style.width = Math.round(d.p * 100) + "%"
  $("sp-progress-text").textContent = d.text
}
async function specTask(cmd, done) {
  specBusy = true
  $("sp-status").textContent = ""
  $("sp-status").className = "status"
  renderSpecII()
  $("sp-progress").querySelector(".bar").style.width = "0%"
  $("sp-progress-text").className = "status"
  $("sp-progress-text").textContent = ""
  $("sp-progress").classList.add("on")
  try {
    const before = spec || {}
    spec = await call(cmd)
    const changed = spec.disc && (!before.disc || before.discName !== spec.discName)
    $("sp-progress-text").className = "status done"
    $("sp-progress-text").textContent = changed ? done : ""
  } catch (e) {
    $("sp-progress-text").className = "status error"
    $("sp-progress-text").textContent = e.message
  } finally {
    specBusy = false
    $("sp-progress").classList.remove("on")
    renderSpecII()
  }
}
$("sp-disc-pick").onclick = () => specTask("specii.disc", "Disc image checked: Spec II 1.10.")
$("sp-log").onclick = () => guarded(() => call("specii.log"))
$("sp-launch").onclick = () => guarded(async () => {
  const status = $("sp-status")
  specBusy = true // the game may download first: progress shows on the left, under the disc image
  renderSpecII()
  status.className = "status"
  status.textContent = "Starting…"
  $("sp-progress-text").textContent = ""
  $("sp-progress").querySelector(".bar").style.width = "0%"
  if (spec && spec.game === "download") $("sp-progress").classList.add("on")
  try {
    clearTimeout(saveTimer); saveTimer = 0
    await call("specii.launch", { settings: state.settings, shown: state.shown })
    status.className = "status done"
    status.textContent = "Spec II started."
    if (spec) spec.running = true // until the next state says otherwise (a game that closed early shows then)
    setTimeout(loadSpecII, 2500)
  } catch (e) {
    status.className = "status error"
    status.textContent = e.message
  } finally {
    specBusy = false
    $("sp-progress").classList.remove("on")
    $("sp-progress-text").textContent = ""
    renderSpecII()
  }
})

for (const b of document.querySelectorAll("[data-url]")) if (!b.id.startsWith("mods-")) b.onclick = () => guarded(() => call("url", b.dataset.url))

// (once every script is in: shell.js picks the first page)
document.addEventListener("DOMContentLoaded", () => begin())
setInterval(() => {
  if (document.hidden || saveTimer || !state || layer() || document.activeElement.tagName === "SELECT") return
  if (at("saves") || at("saves/backups")) loadSaves(); else if (at("options/legacy") || at("ztune") || at("ztune/specii")) { if (!specBusy) loadSpecII() } else { refresh(); if (at("mods/installed") && !modsBusy) loadMods() }
}, 5000)
