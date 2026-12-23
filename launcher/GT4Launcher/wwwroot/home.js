"use strict"
// The garage: the game's own, photographed in a run out of sight with a copy of the save (Garage.cs), the save's figures
// as the game shows them, and Play. Until there is a picture, and where there can't be one, a garage drawn here.

let garage = null // garage.state: { card, save, lastSaved, picture, empty, words, current, art, making }
let garageSays = ""

const garageName = () => (figures().garage || "Garage")

async function garageLook() {
  try {
    const was = JSON.stringify(garage && garage.art)
    garage = await call("garage.state")
    if (JSON.stringify(garage.art) !== was) bar()
  } catch { }
  homeRender()
}
let garageAsked = ""
async function garageMake() {
  if (!garage || !state || garage.current && garage.art || state.checks.running || !state.checks.disc || !state.checks.exe) return
  const key = [garage.card, garage.lastSaved, state.settings.vspec, state.settings.rygar].join()
  if (garageAsked === key) return // once for each state of the save: one that fails isn't tried again and again
  garageAsked = key
  garageSays = "Opening your garage…"
  homeRender()
  try { garage = await call("garage.make") } catch { }
  garageSays = ""
  bar()
  homeRender()
  if (at("home")) $("title").textContent = garageName()
}
events.garage = (d) => { garageSays = d.text + "…"; homeRender() }

// What the game's Home says, by what it is.
function figures() {
  return garage && garage.words || {}
}
const day = (t) => {
  if (!t) return ""
  const d = new Date(t), now = new Date(), days = Math.round((new Date(now.getFullYear(), now.getMonth(), now.getDate()) - new Date(d.getFullYear(), d.getMonth(), d.getDate())) / 864e5)
  const time = d.toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" })
  return days === 0 ? "today, " + time : days === 1 ? "yesterday, " + time : days < 7 ? `${days} days ago` : d.toLocaleDateString([], { day: "numeric", month: "long", year: "numeric" })
}

function homeRender() {
  if (!state) return
  const f = figures(), c = state.checks, saved = !!(garage && garage.save), x = experience()
  const put = (id, v) => { $(id).textContent = v || "–"; $(id).parentNode.hidden = !v }
  put("g-done", f.complete || (saved ? "" : "0.0 %")); put("g-aspec", f.aspec || (saved ? "" : "0")); put("g-bspec", f.bspec || (saved ? "" : "0")); put("g-days", f.days || (saved ? "" : "0"))
  $("g-xp").textContent = x.name
  put("g-cars", f.cars || (saved ? "" : "0"))
  $("g-card").textContent = saved ? c.card : "None yet"

  const pic = garage && (garage.picture || !saved && garage.empty), img = $("bay-car")
  // (an older garage's picture is darker, until the new one is made)
  const old = !!(garage && garage.picture && !garage.current)
  if (img.old !== old) { img.old = old; img.dataset.src = "" }
  art(img, pic ? "disc/" + pic : "", { cover: [.5, .6], after: old ? (x, w, h) => { x.fillStyle = "#0006"; x.fillRect(0, 0, w, h) } : null })
  art($("bay-own"), drawing(BAY), { cover: [.5, 1] }).hidden = !!pic
  const car = $("g-car")
  car.replaceChildren()
  if (saved && f.car) { car.append(f.car); if (f.power) car.append(el("small", "", [f.power, f.weight, f.engine].filter(Boolean).join("   "))) }
  else if (!saved) car.append("Your garage is empty", el("small", "plain", "Buy your first car in GT Mode, and it will be waiting here."))
  $("g-making").hidden = !garageSays
  $("g-making").textContent = garageSays

  const head = $("head-car")
  head.replaceChildren()
  if (saved && f.car) { head.append(el("span", "sw"), f.car) ; if (f.colour) head.firstChild.style.background = f.colour }
  if (saved && f.money) head.append(el("span", "cr", "Cr."), f.money)
  if (saved && f.date) { const d = el("span", "date"), [n, m] = f.date.split(" "); d.append(el("b", "", n), el("i", "", m)); head.append(d) }

  const play = $("launch")
  play.disabled = false
  block(play, (!c.exe || c.running) && cantPlay(c))
  play.textContent = c.running ? "Playing" : "Play"
  play.dataset.help = !c.exe ? "gt4pc.exe is missing from this install" : !c.disc ? "Play: Choose your Gran Turismo 4 disc first" : saved ? `Play: Start Gran Turismo 4 with ${x.name}` : "Play: Start Gran Turismo 4 for the first time"
  const after = $("g-after")
  after.replaceChildren()
  if (!c.exe) after.append("The game is missing", el("small", "", "gt4pc.exe isn't in this install. If your antivirus took it away, allow it there."))
  else if (!c.disc) after.append("Choose your disc", el("small", "", "Play asks for your Gran Turismo 4 disc image."))
  else if (saved) after.append(f.days ? `Continue from day ${f.days}` : "Continue your career", el("small", "", `Last played ${day(garage.lastSaved)}`))
  else after.append("Start a new career", el("small", "", "GT4 makes your save on a new memory card."))
  $("g-sale").replaceChildren()
  if (saved && f.sale) $("g-sale").append("Sale this week", el("b", "", f.sale))
}

$("launch").onclick = () => guarded(async () => {
  if (!state.checks.disc) return askDisc()
  const status = $("status")
  $("launch").disabled = true
  status.className = "status"
  status.textContent = "Starting…"
  stopSong()
  try {
    clearTimeout(saveTimer); saveTimer = 0
    await call("launch", { settings: state.settings, shown: state.shown })
    status.textContent = ""
    state.checks.running = true
    homeRender()
    setTimeout(refresh, 2500)
  } catch (e) {
    status.className = "status error"
    status.textContent = e.message
    $("launch").disabled = false
  }
})
// the game has closed: its save may be another one now
let wasRunning = false
async function afterState() {
  const running = !!(state && state.checks.running)
  if (wasRunning && !running) { await garageLook(); garageMake(); loudness() }
  wasRunning = running
}

// ---- drawn here: the tiles' pictures until the disc's own are there, and an empty garage

const metal = (id) => `<defs><linearGradient id="${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f0f1f4"/><stop offset=".5" stop-color="#a5a8b0"/><stop offset="1" stop-color="#5a5d64"/></linearGradient><linearGradient id="${id}a" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffd97a"/><stop offset="1" stop-color="#c07a08"/></linearGradient></defs>`
const icon = (id, body) => `<svg viewBox="0 0 130 92">${metal(id)}${body}</svg>`
const ICONS = {
  home: icon("i1", `<path d="M10 90V14L65 3l55 11v76z" fill="#3a3a3e"/><g fill="url(#i1)" stroke="#2c2e33">${[0, 1, 2, 3, 4].map((i) => `<rect x="20" y="${20 + i * 14}" width="90" height="13"/>`).join("")}</g>`),
  graphics: icon("i2", `<path d="M12 10l106-4v74l-106 6z" fill="url(#i2)" stroke="#2c2e33" stroke-width="2"/>${["#d8d8d8", "#d6d02c", "#2ec4c4", "#38b838", "#c43cc4", "#c83232", "#3636c8"].map((c, i) => `<rect x="${23 + i * 12}" y="19" width="12" height="50" fill="${c}"/>`).join("")}`),
  controls: icon("i3", `<circle cx="65" cy="46" r="37" fill="none" stroke="#1d1d20" stroke-width="12"/><circle cx="65" cy="46" r="37" fill="none" stroke="#5a5a60" stroke-width="3"/><path d="M29 40h28l8-8 8 8h28v9H75l-5 33H60l-5-33H29z" fill="url(#i3)" stroke="#1d1d20" stroke-width="2"/>`),
  sound: icon("i4", `<circle cx="58" cy="46" r="40" fill="#2a2a2e"/><circle cx="58" cy="46" r="34" fill="url(#i4)"/><circle cx="58" cy="46" r="25" fill="#3a3a3f"/><circle cx="58" cy="46" r="10" fill="url(#i4)"/><path d="M98 66V18l20-6v46" fill="none" stroke="#f4f4f6" stroke-width="6"/><ellipse cx="91" cy="67" rx="9" ry="7" fill="#f4f4f6"/><ellipse cx="111" cy="59" rx="9" ry="7" fill="#f4f4f6"/>`),
  saves: icon("i5", `<path d="M34 6h56l8 8v70H34z" fill="#1c1c1f" stroke="#55555b" stroke-width="2"/><rect x="42" y="16" width="46" height="26" fill="#3a3a40"/><path d="M52 66l28-14v28z" fill="#e59d1f"/>`),
  ztune: icon("i10", `<g transform="translate(16 2) scale(1.04 .76)"><path fill="#0b0a0a" stroke="#b9bac4" stroke-width="2" d="M25.8 2h66.0L68.0 114H2.0Z"/><path fill="#2563eb" d="M2.0 108h67.3L68 118H0Z"/><path fill="#eceef2" d="M14.7 104 18.5 88 54.2 28H33.9L37.7 10H78.7L75 27.2L38.8 88H60.7L56.9 104Z"/></g>`),
  mods: icon("i6", `<g transform="rotate(38 65 46)"><rect x="46" y="2" width="38" height="32" rx="5" fill="url(#i6)" stroke="#2c2e33" stroke-width="2"/><path d="M46 12h38M46 18h38" stroke="#2c2e33" stroke-width="2.5"/><path d="M59 34h12l4 34H55z" fill="url(#i6)" stroke="#2c2e33" stroke-width="2"/><circle cx="65" cy="74" r="15" fill="url(#i6)" stroke="#2c2e33" stroke-width="2"/><circle cx="65" cy="74" r="7.5" fill="#33343a"/></g>`),
  options: icon("i7", [[22, 8, "#6b8fc4"], [68, 8, "#c8a040"], [22, 48, "#b05050"], [68, 48, "#5da05d"]].map(([x, y, c]) => `<rect x="${x}" y="${y}" width="40" height="34" fill="url(#i7)" stroke="#2c2e33" stroke-width="2"/><rect x="${x}" y="${y}" width="40" height="6" fill="#2b231d"/><circle cx="${x + 20}" cy="${y + 20}" r="8" fill="${c}"/>`).join("")),
  update: icon("i8", `<path d="M14 54h22v16h58V54h22v26q0 8-8 8H22q-8 0-8-8z" fill="url(#i8)" stroke="#2c2e33" stroke-width="2.5"/><path d="M53 4h24v28h21L65 65 32 32h21z" fill="url(#i8a)" stroke="#5b3800" stroke-width="2.5" stroke-linejoin="round"/>`),
  exit: icon("i9", `<rect x="20" y="22" width="90" height="48" rx="5" fill="#12803a" stroke="#e8f4ea" stroke-width="3"/><path d="M36 40h34V30l22 16-22 16V52H36z" fill="#e8f4ea"/>`),
}
const BAY = `<svg viewBox="0 0 1312 480" preserveAspectRatio="xMidYMax slice"><defs><radialGradient id="b1" cx=".5" cy=".2" r=".8"><stop offset="0" stop-color="#4b4b4e"/><stop offset="1" stop-color="#0c0c0d"/></radialGradient><linearGradient id="b2" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1c1c1e"/><stop offset="1" stop-color="#48484b"/></linearGradient></defs>
<rect width="1312" height="480" fill="url(#b1)"/><path d="M0 380h1312v100H0z" fill="url(#b2)"/><g fill="#161617" stroke="#2f2f32" stroke-width="3"><rect x="120" y="150" width="190" height="230"/><path d="M120 200h190M120 250h190M120 300h190"/><rect x="980" y="110" width="250" height="24"/><rect x="980" y="180" width="250" height="24"/><rect x="1000" y="260" width="210" height="120"/><circle cx="400" cy="342" r="38"/><circle cx="400" cy="342" r="18"/></g><ellipse cx="656" cy="430" rx="330" ry="26" fill="#0006"/></svg>`
