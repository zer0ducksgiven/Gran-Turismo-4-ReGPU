"use strict"
// The first start: the player's disc, what is made from it, the experience, and how they want to drive. Each can be
// gone back to, and all of it can be done again (Options, This launcher).

// Someone who has played before is only asked for the disc, when it isn't where it was; nothing they chose is asked again.
const known = () => !!state.settings.launcherSetup || !!state.checks.save
let discOnly = false
let discGiven = false // the installer asked for the disc already: no step of its own, and nothing to go back to
function askDisc() { discOnly = known(); discGiven = false; go("start/disc") }
function stepNames() { [...$("steps").children].forEach((e, i) => { e.hidden = discGiven && !i; e.textContent = `${i + (discGiven ? 0 : 1)} ${["Disc", "Experience", "Controls"][i]}` }) }
const needsStart = () => !state.checks.disc || (!state.settings.launcherSetup && !state.checks.save)
const startPage = (inner, cls) => { const s = $("s-start"); s.className = "s " + (cls || ""); s.innerHTML = inner; return s }
let found = null, xpNow = "ztune"

function startEnter() {
  asking = true
  const n = { "start/disc": 0, "start/prep": 0, "start/xp": 1, "start/drive": 2 }[place] ?? 2
  ;[...$("steps").children].forEach((e, i) => { e.className = i === n ? "now" : i < n ? "done" : "" })
  if (at("start/disc")) discPage()
  else if (at("start/prep")) prepPage()
  else if (at("start/xp")) xpPage()
  else if (at("start/drive")) { $("title").textContent = "Controls"; startPage(`<div class="stage"><div class="sub">How do you want to drive?<small>You can change it at any time. Everything that is connected works.</small></div><div class="dcards big" id="start-cards"></div></div>`); deviceCards($("start-cards")) }
}

// ---- 1: the disc

async function discPage() {
  $("title").textContent = "Welcome"
  startPage(`<div class="stage"><div class="sub">Choose your Gran Turismo 4 disc image<small>You must provide an original copy of the game Gran Turismo 4 (SCUS-97328)</small></div>
    <div class="dlg disclist"><h3 id="disc-head">Looking on this computer…</h3><div class="scroll" id="disc-rows"></div><div class="bt" id="disc-bt"></div></div>
    <div class="discpic"><div class="disc"></div><b>Gran Turismo 4</b><span>USA, SCUS-97328<br>.iso or .chd</span></div></div>`)
  $("disc-bt").append(button("pill", "Choose a file…", "Choose a file: Find the disc image yourself", async () => { try { state = await call("disc.pick"); if (state.checks.disc) used() } catch (e) { toast(e.message) } }))
  let list = found
  if (!list) try { list = found = await call("disc.find") } catch { list = [] }
  if (state.settings.disc && state.checks.disc && !list.some((f) => f.path === state.settings.disc)) try { list = [await call("disc.look"), ...list] } catch { }
  if (!at("start/disc")) return
  const good = list.some((f) => f.good)
  $("disc-head").textContent = good ? "Found on this computer" : list.length ? "Found, but not the disc the game needs" : "No disc image found"
  const rows = list.map((f) => {
    const b = button("cardrow", "", f.good ? "Use this disc" : "The game needs the American disc, SCUS-97328", async () => {
      if (!f.good) return blip("disable")
      try { state = await call("disc.use", { path: f.path }); used() } catch (e) { toast(e.message) }
    })
    const name = el("span", "", f.name)
    name.append(el("small", "", f.folder || "This computer"))
    b.append(name, el("span", "", (f.bytes / 1e9).toFixed(1) + " GB"), el("span", "st " + (f.good ? "ok" : "bad"), f.note + (f.good && f.note !== "Not checked" ? "  ✓" : "")))
    if (f.good && !document.querySelector("#disc-rows .on") && f === list.find((x) => x.good)) b.classList.add("on")
    return b
  })
  if (!rows.length) rows.push(el("p", "hint", "Copy your disc to this computer as an .iso, or show us where it is."))
  $("disc-rows").replaceChildren(...rows)
  if (good || layer()) land(); else focusOn($("disc-bt").firstChild, true)
}
function used() { render(); go("start/prep") }

// ---- what is made from it: once for each disc

async function prepPage() {
  $("title").textContent = "Welcome"
  const names = ["Disc image", "Menu sounds", "Menu music", "Your garage"]
  startPage(`<div class="prep">${"<div class='slat'></div>"}${names.map((n) => `<div class="slat"><span>${n}</span><b class="wait">Waiting</b></div>`).join("")}<div class="slat"></div><div class="slat"><div class="big-bar"><i id="prep-bar"></i></div></div>${"<div class='slat'></div>".repeat(5)}</div>`)
  $("help").textContent = "Getting ready. This happens only once."
  const say = (i, text, done) => { const b = document.querySelectorAll("#s-start .slat b")[i]; if (b) { b.textContent = text; b.className = done ? "" : "wait" } }
  const bar = (p) => { if ($("prep-bar")) $("prep-bar").style.width = p * 100 + "%" }
  const here = () => at("start/prep")
  bar(.05)
  try {
    const d = await call("disc.look")
    if (!d.good && !known() && here()) { discGiven = false; return go("start/disc", true) } // (not an image the game can use: ask after all)
    say(0, d.note === "Not checked" ? "Ready" : d.note + ", correct", true)
  } catch { say(0, "Ready", true) }
  bar(.2)
  audio.disc = null
  await loadSounds()
  if (!here()) return
  say(1, Object.keys(audio.sounds).length ? "Ready" : "Not from this disc", true); bar(.4)
  say(2, audio.tracks.length ? `${audio.tracks.length} songs` : "Not from this disc", true); bar(.5)
  say(3, "Opening…")
  events.garage = ((was) => (d) => { was(d); say(3, d.text); bar({ "Starting GT4": .55, "Opening GT Mode": .65, "Driving home": .75, "Taking its picture": .85 }[d.text] || .6) })(events.garage)
  // (it goes on behind the questions; no one waits for it longer than this)
  await Promise.race([garageMake(), new Promise((ok) => setTimeout(ok, 45000))])
  if (!here()) return
  bar(1); say(3, garage && garage.current ? "Ready" : "Later", true)
  setTimeout(() => { if (here()) discOnly ? startEnd() : go("start/xp", true) }, 700)
}

// ---- 2: the experience, the whole screen

function xpPage() {
  $("title").textContent = "Choose your experience"
  const offered = ["enhanced", "ztune"] // (Original and Original HD are chosen in Options)
  xpNow = known() && offered.includes(experience().key) ? experience().key : "ztune"
  const s = startPage(`${offered.map((key) => `<canvas class="xp-bg" data-xp="${key}"></canvas>`).join("")}<div class="xp-panel"><h2 id="xp-name"></h2><p id="xp-about"></p><div class="facts" id="xp-facts"></div><div class="seg" id="xp-seg"></div></div>`, "xp")
  for (const key of offered) {
    const x = XP[key]
    const b = button("", x.name, "You can change this at any time", () => { xpNow = key; xpDraw(); if (!known() || key !== experience().key) chooseXp(key); go("start/drive") })
    b.dataset.xp = key
    b.onfocus = b.onmouseenter = () => { if (xpNow !== key) { xpNow = key; xpDraw() } }
    s.querySelector("#xp-seg").append(b)
  }
  // (all of them are made ready at once, so that going from one to the next only shows another)
  for (const c of s.querySelectorAll(".xp-bg")) art(c, `x_${c.dataset.xp}.jpg`, { cover: [.5, .5] })
  xpDraw()
}
function xpDraw() {
  const x = XP[xpNow]
  for (const c of document.querySelectorAll("#s-start .xp-bg")) c.classList.toggle("on", c.dataset.xp === xpNow)
  const logo = { ztune: "ztune_title.svg" }[xpNow]
  if (logo) { const i = el("img"); i.src = logo; i.alt = x.name; $("xp-name").replaceChildren(i) } else $("xp-name").textContent = x.name
  if (xpNow === "ztune") $("xp-name").append(el("span", "rec", "Recommended"))
  $("xp-about").textContent = x.about
  const facts = xpNow === "ztune" && interiors && !interiors.current ? [...x.facts, ["Downloads", `3D interiors, ${Math.round(interiors.bytes / 1048576)} MB`]] : x.facts
  $("xp-facts").replaceChildren(...facts.map(([a, b]) => { const e = el("span", "", a); e.append(el("b", "", b)); return e }))
  for (const b of $("xp-seg").children) b.classList.toggle("on", b.dataset.xp === xpNow)
}
function startXp(d) {
  const all = [...$("xp-seg").children], n = Math.max(0, Math.min(all.length - 1, all.findIndex((b) => b.dataset.xp === xpNow) + d))
  focusOn(all[n])
}

// ---- back, and the end

function startBack() {
  blip("cancel")
  if (at("start/drive")) return go("start/xp", true)
  if (at("start/xp") && discGiven) return
  if (at("start/xp")) return go("start/disc", true)
  if (known()) { asking = discOnly = false; go("home", true) } // (without a disc too: Play asks for it)
}
function startKeys(n) {
  if (at("start/prep")) return []
  return [...(at("start/xp") ? [[n.side, "Browse"]] : []), [n.ok, at("start/xp") ? "Choose" : "Select"], ...((at("start/disc") && !known()) || (at("start/xp") && discGiven) ? [] : [[n.back, "Back"]])]
}
function startDone() {
  // (the modern layout, unless the save's or another was chosen)
  change({ launcherSetup: true, ...(state.settings.padLayout || known() ? {} : { padLayout: "modern" }) })
  startEnd()
}
function startEnd() {
  asking = discOnly = discGiven = false
  go("home")
  garageLook().then(garageMake)
}
