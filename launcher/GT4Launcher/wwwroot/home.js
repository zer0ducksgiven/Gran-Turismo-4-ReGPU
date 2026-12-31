"use strict"
// The garage: the game's own, photographed in a run out of sight with a copy of the save (Garage.cs), the save's figures
// as the game shows them, and Play. Until there is a picture, and where there can't be one, a garage drawn here.

let garage = null // garage.state: { card, save, lastSaved, picture, empty, words, current, making }
let garageSays = ""

const garageName = () => (figures().garage || "Garage")

async function garageLook() {
  try {
    garage = await call("garage.state")
  } catch { }
  homeRender()
}
let garageAsked = ""
async function garageMake() {
  if (!garage || !state || garage.current || state.checks.running || !state.checks.disc || !state.checks.exe) return
  const key = [garage.card, garage.lastSaved, state.settings.vspec, state.settings.rygar].join()
  if (garageAsked === key) return // once for each state of the save: one that fails isn't tried again and again
  garageAsked = key
  garageSays = "Opening your garage…"
  homeRender()
  try { garage = await call("garage.make") } catch { }
  garageSays = ""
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
  const says = garageSays || (interiorsAt !== null ? `Downloading 3D interiors, ${Math.round(interiorsAt * 100)}%` : photosAt !== null ? `Downloading car pictures, ${Math.round(photosAt * 100)}%` : "")
  $("g-making").hidden = !says
  $("g-making").textContent = says

  const head = $("head-car")
  head.replaceChildren()
  if (saved && f.car) { head.append(el("span", "sw"), f.car) ; if (f.colour) head.firstChild.style.background = f.colour }
  if (saved && f.money) head.append(el("span", "cr", "Cr."), f.money)
  if (saved && f.date) { const d = el("span", "date"), [n, m] = f.date.split(" "); d.append(el("b", "", n), el("i", "", m)); head.append(d) }

  const play = $("launch")
  play.disabled = false
  block(play, (!c.exe || c.running) && cantPlay(c))
  play.textContent = c.running ? "Playing" : "Play"
  play.dataset.help = !c.exe ? (state.platform === "mac" ? "gt4pc" : "gt4pc.exe") + " is missing from this install" : !c.disc ? "Play: Choose your Gran Turismo 4 disc first" : saved ? `Play: Start Gran Turismo 4 with ${x.name}` : "Play: Start Gran Turismo 4 for the first time"
  const after = $("g-after")
  after.replaceChildren()
  if (!c.exe) after.append("The game is missing", el("small", "", state.platform === "mac" ? "Keep GT4 ReGPU inside the GT4-ReGPU-Mac folder, with gt4pc and the rest." : "gt4pc.exe isn't in this install. If your antivirus took it away, allow it there."))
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
  if (wasRunning && !running) { await garageLook(); garageMake(); loudness(); if (typeof wheelSync === "function") wheelSync(true) }
  else if (!wasRunning && running && typeof wheelSync === "function") wheelSync()
  wasRunning = running
}

// ---- drawn here: an empty garage

const BAY = `<svg viewBox="0 0 1312 480" preserveAspectRatio="xMidYMax slice"><defs><radialGradient id="b1" cx=".5" cy=".2" r=".8"><stop offset="0" stop-color="#4b4b4e"/><stop offset="1" stop-color="#0c0c0d"/></radialGradient><linearGradient id="b2" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1c1c1e"/><stop offset="1" stop-color="#48484b"/></linearGradient></defs>
<rect width="1312" height="480" fill="url(#b1)"/><path d="M0 380h1312v100H0z" fill="url(#b2)"/><g fill="#161617" stroke="#2f2f32" stroke-width="3"><rect x="120" y="150" width="190" height="230"/><path d="M120 200h190M120 250h190M120 300h190"/><rect x="980" y="110" width="250" height="24"/><rect x="980" y="180" width="250" height="24"/><rect x="1000" y="260" width="210" height="120"/><circle cx="400" cy="342" r="38"/><circle cx="400" cy="342" r="18"/></g><ellipse cx="656" cy="430" rx="330" ry="26" fill="#0006"/></svg>`
