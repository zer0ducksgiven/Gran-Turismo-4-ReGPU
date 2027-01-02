"use strict"
// The controls' own screens: how one wants to drive, what each button of a controller does (and changing it), the
// keyboard's keys, and a wheel set up step by step. The settings behind them are the same as on the Controls pages.

const firstTime = () => !!(state && !state.settings.launcherSetup) || asking
let asking = false // the first start's questions are on the screen (start.js)

// ---- which controller

const pad0 = () => padsNow.find((p) => p.buttons.some((b) => b > .5)) || padsNow[0]
const padName = (p) => /dualsense/i.test(p.name) ? "DualSense" : /dualshock|054c|wireless controller/i.test(p.name) ? "DualShock 4" : /x-?box|xinput|microsoft/i.test(p.name) ? "Xbox controller" : p.name.replace(/^(Sony Interactive Entertainment|Microsoft)\s+/i, "")
const wheel0 = () => wmDevices.find((d) => d.wheel && d.forceFeedback) || wmDevices.find((d) => d.wheel)

function deviceCards(box) {
  const p = pad0(), w = wheel0()
  const cards = [
    ["pad", "Controller", p && p.kind === "ps" ? "ps" : "xb", p ? `${padName(p)}, connected` : "None connected", !!p, "Controller: What its buttons do, with ready-made layouts"],
    ["wheel", "Steering wheel", "wheel", w ? `${w.name}, connected` : wheels ? "None connected" : "Looking for one…", !!w, "Steering wheel: Set it up step by step"],
    ["keys", "Keyboard and mouse", "keys", "Always ready", true, "Keyboard and mouse: See the keys"],
  ].filter(([key]) => key !== "wheel" || state.platform !== "mac") // (no wheels on the Mac yet)
  if (box.childElementCount !== cards.length) box.replaceChildren(...cards.map(([key, name, , , , help]) => {
    const b = el("button", "dcard"), pic = el("div", "pic"), img = el("canvas"), said = el("p")
    pic.append(img)
    said.append(el("i"), el("span"))
    b.append(pic, el("h4", "", name), said)
    b.dataset.help = help
    b.onclick = () => go("drive/" + (key === "wheel" ? "wheel/1" : key))
    return b
  }))
  cards.forEach(([key, , pic, said, there], i) => {
    const b = box.children[i]
    art(b.querySelector("canvas"), `drive/${pic}.svg`)
    b.querySelector("i").className = there ? "" : "no"
    b.querySelector("p span").textContent = said
  })
}

// ---- a controller's buttons (src/hal/pad_layout.cpp has the same lists)

const JOBS = { accelerate: "Accelerate", brake: "Brake", handbrake: "Handbrake", shift_up: "Shift up", shift_down: "Shift down", reverse: "Reverse", nitrous: "Nitrous", look_back: "Look back", look_left: "Look left", look_right: "Look right",
  look_front: "Look ahead", rear_view: "Rear view", change_view: "Change view", best_line: "Best line", ghost: "Ghost", pause: "Pause", steer_left: "Steer left", steer_right: "Steer right", none: "Nothing" }
const GT4S = { left: "steer_left", right: "steer_right", up: "ghost", down: "none", triangle: "reverse", circle: "handbrake", cross: "accelerate", square: "brake", l1: "look_back", r1: "nitrous", l2: "shift_down", r2: "shift_up", l3: "none", r3: "best_line", start: "pause", select: "change_view" }
const LAYOUTS = {
  forza: { r2: "accelerate", l2: "brake", square: "shift_down", circle: "shift_up", cross: "handbrake" },
  shoulder: { r2: "accelerate", l2: "brake", l1: "shift_down", r1: "shift_up", cross: "handbrake", circle: "look_back", square: "nitrous" },
  modern: { r2: "accelerate", l2: "brake", cross: "shift_up", square: "shift_down" },
  original: {},
}
// (nothing chosen: a new player gets Modern; a career already begun keeps the buttons in its save, which only the game knows,
// and which are Z-tune's modern ones in place of GT4's own while its feature is on; auto: the game has looked, and it is those)
const nobodys = (s = state.settings) => s.vspec && !evoOffSet(s).has("modern_pad") ? "modern" : "original"
const layoutSet = () => { const l = state.settings.padLayout; return l === "auto" ? nobodys() : l || (firstTime() && !known() ? "modern" : "") }
const layoutName = () => layoutSet() || nobodys()
function jobs() {
  const s = state.settings
  if (s.padLayout !== "custom") return { ...GT4S, ...LAYOUTS[layoutName()] }
  return { ...GT4S, ...Object.fromEntries((s.padButtons || "").split(" ").map((w) => w.split(":")).filter(([b, f]) => b in GT4S && f in JOBS)) }
}
const jobsText = (j) => Object.entries(j).map(([b, f]) => `${b}:${f}`).join(" ")
function setJob(button, job) {
  const j = { ...jobs(), [button]: job }
  const same = Object.keys(LAYOUTS).find((k) => jobsText({ ...GT4S, ...LAYOUTS[k] }) === jobsText(j))
  change(same ? { padLayout: same } : { padLayout: "custom", padButtons: jobsText(j) })
}
// where each button is on its picture (1280 wide), its sign, and its number in the Gamepad API
const SPOTS = {
  ps: { l2: [280, 46, "L2", 6], l1: [236, 74, "L1", 4], select: [374, 108, "Create", 8], dpad: [278, 227, "D-pad"], ls: [455, 350, "L"], r2: [1010, 46, "R2", 7], r1: [1054, 74, "R1", 5], start: [916, 108, "Options", 9], triangle: [1044, 146, "△", 3], circle: [1131, 227, "○", 1], cross: [1044, 326, "✕", 0], square: [956, 259, "▢", 2], rs: [835, 350, "R"] },
  xb: { l2: [330, 52, "LT", 6], l1: [262, 92, "LB", 4], select: [554, 265, "View", 8], dpad: [483, 468, "D-pad"], ls: [328, 258, "L"], r2: [956, 52, "RT", 7], r1: [1024, 92, "RB", 5], start: [732, 265, "Menu", 9], triangle: [998, 188, "Y", 3], circle: [1081, 269, "B", 1], cross: [993, 368, "A", 0], square: [905, 301, "X", 2], rs: [812, 434, "R"] },
}
const SIDES = { ps: [["select", "l2", "l1", "dpad", "ls"], ["start", "r2", "r1", "triangle", "circle", "square", "cross", "rs"]], xb: [["select", "l2", "l1", "ls", "dpad"], ["start", "r2", "r1", "triangle", "circle", "square", "cross", "rs"]] }
const SHOWN = { forza: ["circle", "square"], shoulder: ["r1", "l1"], modern: ["cross", "square"], original: ["cross", "square"] } // what sets each layout apart
let padShown = "ps"

const stage = (inner) => { const s = $("s-drive"); s.className = "s"; s.innerHTML = `<div class="stage">${inner}</div>`; artIn(s); return s.firstChild }
const button = (cls, text, help, f) => { const b = el("button", cls, text); if (help) b.dataset.help = help; b.onclick = f; return b }

function padScreen() {
  const p = pad0(), kind = padShown = p ? p.kind : padKind === "ps" ? "ps" : "xb"
  $("title").textContent = p ? padName(p) : kind === "ps" ? "PlayStation controller" : "Xbox controller"
  const box = stage(`<div class="lay" id="pad-lay"></div><canvas data-art="drive/${kind}.svg" class="padpic"></canvas><svg viewBox="0 0 1920 888" class="lines" id="pad-lines"></svg><div id="pad-jobs"></div><div class="strip" id="pad-strip"></div>`)
  for (const [key, name] of [["modern", "Modern"], ["forza", "Forza"], ["shoulder", "Bumpers"], ["original", "Original"], ["custom", "My own…"]]) {
    const b = button("", name, { forza: "Forza: The triggers are the pedals, the face buttons shift", shoulder: "Bumpers: The triggers are the pedals, the bumpers shift", modern: "Modern: The triggers are the pedals, the lower face button shifts up", original: "Original: Gran Turismo 4's own buttons", custom: "My own: Choose a button, then what it does" }[key],
      () => { change(key === "custom" ? { padLayout: "custom", padButtons: jobsText(jobs()) } : { padLayout: key }); if (key === "custom") toast("Choose a button to change what it does.", true) })
    b.dataset.layout = key
    box.querySelector("#pad-lay").append(b)
  }
  SIDES[kind].forEach((side, right) => side.forEach((id, i) => {
    const fixed = id === "ls" || id === "rs" || id === "dpad"
    const b = button("co" + (right ? "" : " l"), "", "", () => fixed ? blip("disable") : pickList(SPOTS[kind][id][2], Object.entries(JOBS).map(([value, name]) => ({ value, name })), jobs()[id], (v) => setJob(id, v)))
    b.append(el("em", "", SPOTS[kind][id][2]), el("span"))
    b.dataset.button = id
    b.style.top = 13.4 + i * 8 + "rem"
    box.querySelector("#pad-jobs").append(b)
  }))
  padRender()
}
function padRender() {
  if (!$("pad-jobs")) return
  const s = state.settings, j = jobs(), layout = layoutSet(), k = 780 / 1280
  for (const b of $("pad-lay").children) b.classList.toggle("on", b.dataset.layout === layout)
  let lines = ""
  for (const b of $("pad-jobs").children) {
    const id = b.dataset.button, left = b.classList.contains("l"), job = id === "ls" ? "Steer" : id === "rs" ? (s.lookCamera ? "Look around" : "Pedals") : id === "dpad" ? "Steer" : JOBS[j[id]]
    const text = b.querySelector("span"); if (text.textContent !== job) text.textContent = job
    b.dataset.help = `${b.firstChild.textContent}: ${job}`
    const hot = (SHOWN[layout] || Object.keys(GT4S).filter((x) => j[x] !== GT4S[x])).includes(id)
    b.classList.toggle("hot", hot)
    const [px, py] = SPOTS[padShown][id], x = 570 + px * k, y = 192 + py * k, ey = parseFloat(b.style.top) * 10 + 26, ex = left ? 496 : 1424, mx = ex + (left ? 44 : -44)
    lines += `<path d="M${ex} ${ey}L${id === "select" || id === "start" ? x : mx} ${ey}L${x} ${y}" fill="none" stroke="${hot ? "#f0a92e" : "#1b1b1d"}" stroke-width="${hot ? 4 : 2.5}"/><circle cx="${x}" cy="${y}" r="${hot ? 9 : 6}" fill="${hot ? "#f0a92e" : "#1b1b1d"}" stroke="#fff" stroke-width="2"/>`
  }
  $("pad-lines").innerHTML = lines
  const strip = $("pad-strip"), items = [["Right stick", s.lookCamera ? "Looks around" : "Pedals", () => change({ lookCamera: !state.settings.lookCamera }), "Right stick: The race camera, or GT4's own pedals"], ["Stick deadzones", ownSticks() ? [...new Set(STICKS.map((x) => zoneOf(x) + " %"))].join(", ") : "Automatic…", sticksOpen, "Stick deadzones: Try both sticks and set where they begin"]]
  if (padShown === "ps") items.unshift(["Trigger effects", s.triggerEffects ? "On" : "Off", () => change({ triggerEffects: !state.settings.triggerEffects }), "Trigger effects: The brake throbs as the ABS works"])
  if (strip.childElementCount !== items.length + 1) {
    strip.replaceChildren(...items.map(([, , f, help]) => { const b = button("", "", help, f); b.append(el("span"), el("b")); return b }), button("pill on", "Looks good", firstTime() ? "Looks good: On to the garage" : "Looks good: Back to Controls", driveDone))
    if (!layer()) focusOn(strip.lastChild, true)
  }
  items.forEach(([name, value, f], i) => { const b = strip.children[i]; b.firstChild.textContent = name; b.lastChild.textContent = value; b.onclick = f })
}

// ---- the sticks: how far each is moved now, and where the game begins to see it (src/hal/iop_pad.cpp, StickBytes)

const ownSticks = () => state.settings.stickDeadzoneLeft >= 0 || state.settings.stickDeadzoneRight >= 0
const STICKS = [["Left", "Left stick: steers", "stickDeadzoneLeft", 0, 24], ["Right", "Right stick: looks around", "stickDeadzoneRight", 2, 27]] // its axes, and an Xbox controller's usual deadzone
const sticksKind = () => (pad0() || { kind: padKind }).kind
const zoneOf = ([, , key, , xb]) => ownSticks() ? state.settings[key] >= 0 ? state.settings[key] : stickDeadzoneStart : sticksKind() === "ps" ? 10 : xb
function sticksOpen() {
  if (!$("sticks").childElementCount) $("sticks").append(...STICKS.map(([side, name, key]) => {
    const box = el("div", "stick"), field = el("label", "field range-field"), text = el("span", "", name.split(":")[0] + " "), input = el("input")
    box.innerHTML = `<div class="rim"><i class="zone"></i><i class="dot"></i></div><div class="said"><span>${name.split(": ")[1][0].toUpperCase() + name.split(": ")[1].slice(1)}</span><b></b></div>`
    Object.assign(input, { type: "range", min: 0, max: 50, step: 1, id: "stick" + side })
    input.dataset.help = `${side} stick: How far it moves before the game sees it`
    input.oninput = () => change({ [key]: +input.value })
    text.append(el("b"))
    field.append(text, input)
    box.append(field)
    return box
  }))
  sticksRender()
  openLayer($("stick-box"), $("stick-seg").querySelector(".on"))
  call("pads.fine", { on: true }).catch(() => { })
  sticksShow()
}
function sticksRender() {
  if (!$("sticks").childElementCount) return
  for (const b of $("stick-seg").children) b.classList.toggle("on", (b.dataset.stick === "own") === ownSticks())
  STICKS.forEach((stick, i) => {
    const box = $("sticks").children[i], input = box.querySelector("input"), zone = zoneOf(stick)
    box.querySelector(".zone").style.width = box.querySelector(".zone").style.height = zone + "%"
    block(input, !ownSticks() && "Automatic uses the usual size for your controller. Choose My own above to set it yourself.")
    input.value = zone
    input.style.setProperty("--p", zone * 2 + "%")
    box.querySelector(".field b").textContent = zone + " %"
  })
}
// (from the pointer's own beat, shell.js: a controller says more each second than a screen can show)
function sticksShow() {
  const p = pad0(), now = p ? p.axes.join() : ""
  if (sticksShow.was === now + state.settings.stickDeadzoneLeft + state.settings.stickDeadzoneRight) return
  sticksShow.was = now + state.settings.stickDeadzoneLeft + state.settings.stickDeadzoneRight
  STICKS.forEach((stick, i) => {
    const box = $("sticks").children[i]
    if (!box) return
    const x = p ? p.axes[stick[3]] : 0, y = p ? p.axes[stick[3] + 1] : 0, far = Math.hypot(x, y), zone = zoneOf(stick) / 100, sees = far <= zone ? 0 : Math.min(1, (far - zone) / (1 - zone))
    const dot = box.querySelector(".dot"), said = box.querySelector(".said b"), text = !p ? "No controller" : sees ? `The game sees ${Math.round(sees * 100)} %` : "The game sees nothing"
    dot.style.transform = `translate(${Math.max(-1, Math.min(1, x)) * 16.4}rem, ${Math.max(-1, Math.min(1, y)) * 16.4}rem)`
    box.classList.toggle("sees", sees > 0)
    if (said.textContent !== text) said.textContent = text
  })
}
$("stick-seg").onclick = (e) => {
  const own = e.target.dataset.stick === "own"
  if (!e.target.dataset.stick || own === ownSticks()) return
  const now = STICKS.map(zoneOf) // (it begins where the usual one is)
  change({ stickDeadzoneLeft: own ? now[0] : -1, stickDeadzoneRight: own ? now[1] : -1 })
}
$("stick-done").onclick = () => closeLayer()
$("open-sticks").onclick = sticksOpen

// ---- the keyboard

const KEYS = [["W ▲", "Accelerate"], ["S ▼", "Brake"], ["A D ◀ ▶", "Steer"], ["Space", "Handbrake"], ["E Shift", "Shift up"], ["Q Ctrl", "Shift down"], ["R", "Reverse"], ["C", "Look back"], ["V Tab", "Change view"], ["Esc P", "Pause"]]
const keyCards = () => KEYS.map(([k, t]) => { const d = el("div", "co key"), s = el("div"); s.append(...k.split(" ").map((x) => el("em", "", x))); d.append(s, el("span", "", t)); return d })
function keysScreen() {
  $("title").textContent = "Keyboard and mouse"
  const box = stage(`<canvas data-art="drive/keys.svg" class="keyspic"></canvas><div class="keygrid"></div><div class="strip"><div><span>Mouse in the menus</span><b>Always on</b></div></div>`)
  box.querySelector(".keygrid").append(...keyCards())
  box.querySelector(".strip").append(button("pill on", "Looks good", "Looks good: These keys always work, beside a controller too", driveDone))
}

// ---- a wheel, step by step

const STEPS = ["Wheel", "Steering", "Pedals", "Shifter", "Feedback", "Test drive"]
const wz = { id: null, phase: 0, base: null, pulled: false, asked: false, timer: 0 }
const wmTarget = (key) => WM_TARGETS.find((t) => t.key === key)
const live = () => wmLive.get(wz.id)
const boundTo = (key) => (wmBindings[key] || [])[0]
function reading(key) { // where a control is now: steering -1 to 1, a pedal 0 to 1
  const bound = boundTo(key)
  const other = key === "throttle" ? boundTo("brake") : key === "brake" ? boundTo("throttle") : null
  const fallback = wz.id && { steer: wz.id + "/a" + wmSteerAxis(wz.id), throttle: wz.id + "/a1", brake: wz.id + "/a5" }[key]
  const src = bound || (fallback && fallback !== other ? fallback : null)
  if (!src) return 0
  const [id, s] = src.split("/"), now = wmLive.get(id)
  if (!now) return 0
  if (s[0] === "b") return now.b[parseInt(s.slice(1))] === "1" ? 1 : 0
  if (s[0] !== "a") return 0
  const n = parseInt(s.slice(1)), v = now.a[n], rest = (now.r || [])[n] || 0
  const span = Math.abs(rest) > 16384 ? 65535 : 32767
  return key === "steer" ? Math.max(-1, Math.min(1, v / 32767)) * (s.endsWith("-") ? -1 : 1) : Math.min(1, Math.abs(v - rest) / span)
}
// what of an H-shifter is set up
const GEARS = ["gear1", "gear2", "gear3", "gear4", "gear5", "gear6", "gear7", "gearr"], HANDBRAKE = 2 + GEARS.length // (step 4's phases: up, down, the gears, the handbrake)
const gearsSet = () => { const n = GEARS.slice(0, -1).findLastIndex(boundTo) + 1; return (n > 1 ? `Gears 1 to ${n}` : "1st gear") + (boundTo("gearr") ? " and reverse" : "") }
const step = () => +place.split("/")[2] || 1
function wheelScreen() {
  const n = step()
  $("title").textContent = "Set up your wheel"
  clearTimeout(wz.timer); wz.timer = 0
  wmListen = null
  wz.phase = 0; wz.base = null; wz.said = ""; wz.asked = false
  const pic = (deg) => `<canvas data-art="drive/base.svg" class="wzpic"></canvas><canvas data-art="drive/rim.svg" class="wzpic" id="wz-rim"></canvas>`
  const bars = ["Throttle", "Brake", "Clutch"].map((t, i) => `<div class="pbar" style="left:${[73.8, 50.4, 27][i]}rem"><div><i id="wz-${t.toLowerCase()}"></i></div>${t}</div>`).join("")
  const flat = `<div class="tests"><div><span>Steering</span><div class="lin"><i id="wz-steer"></i></div></div><div><span>Throttle</span><div class="lin"><i id="wz-throttle"></i></div></div><div><span>Brake</span><div class="lin"><i id="wz-brake"></i></div></div></div>`
  const left = [pic(), pic() + `<div class="turn"><div><span id="wz-lock1"></span><span>0°</span><span id="wz-lock2"></span></div><div class="lin"><i id="wz-steer"></i></div></div>`, bars + `<canvas data-art="drive/pedals.svg" class="pedpic"></canvas>`,
    `<canvas data-art="drive/wheel.svg" class="wzpic small"></canvas><canvas data-art="drive/shift.svg" class="shiftpic"></canvas>`, pic(), pic() + flat][n - 1]
  const box = stage(`<div class="wz">${STEPS.map((t, i) => `<div class="${i + 1 === n ? "on" : i + 1 < n ? "ok" : ""}">${i + 1 < n ? "✓ " : ""}${t}</div>`).join("")}</div>${left}<div class="dlg wd"><h3>${STEPS[n - 1]}</h3><div class="tx"><b id="wz-ask"></b><span id="wz-more"></span></div><div id="wz-rows"></div><div class="bt" id="wz-bt"></div></div>`)
  box.classList.add("wizard")
  wheelRows()
}
const pill = (text, help, f, on) => button("pill" + (on ? " on" : ""), text, help, f)
function wzRow(name, said, cls, f) { const r = el(f ? "button" : "div", "cardrow" + (cls === "go" ? " pick" : "")); r.append(el("span", "", name), el("span", "st " + (cls || "no"), said)); if (f) { r.onclick = f; r.dataset.help = name } return r }
const ask = (big, more) => { $("wz-ask").textContent = big; $("wz-more").textContent = more || "" }
function wheelRows() {
  if (!$("wz-rows")) return
  const n = step(), rows = [], pills = [], next = (text, on = true) => pill(text || "Continue", "", () => go(`drive/wheel/${n + 1}`), on)
  const key = [n, wz.id, wz.phase, wz.said, wz.pulled, wmDevices.map((d) => d.id).join(), JSON.stringify(wmBindings), wmListen && wmListen.key, JSON.stringify(["rygar", "rygarOn", "rygarOff", "wheelRotation", "ffbGain", "ffbConstant", "ffbSpring", "ffbInvert"].map((k) => state.settings[k])), !!wheels].join("|")
  if (wheelRows.key === key && $("wz-rows").childElementCount) return
  wheelRows.key = key
  const set = state.settings
  if (n === 1) {
    if (!wmDevices.length) ask(wheels ? "Plug your wheel in" : "Looking for your wheel…", wheels ? "It appears here within a couple of seconds. Some wheels need their maker's own software running." : "")
    else if (wz.said) ask("This is your wheel", "Everything you connect can be used together: separate pedals, a shifter, a handbrake.")
    else ask("Press any button on your wheel", "So that we know it is the right one.")
    for (const d of wmDevices) rows.push(wzRow(d.name, d.id === wz.id ? "✓ " + (wz.said ? "Button seen" : "Chosen") : "Connected", d.id === wz.id ? "ok" : "no", () => { wz.id = d.id; wz.said = ""; change({ wheel: d.name }); wheelRows() }))
    if (wmDevices.length) pills.push(next()); else pills.push(pill("Use something else", "Back to the other ways to drive", driveBack, true))
  } else if (n === 2) {
    ask([`Turn the wheel to the left`, `Now to the right`, `And back to the centre`, "Your wheel turns the right way"][wz.phase], wz.phase < 3 ? "About half a turn is enough." : "Set the turning angle here to the same as in your wheel's own software.")
    ;["Left", "Right", "Centre"].forEach((t, i) => rows.push(wzRow(t, i < wz.phase ? "✓" : i === wz.phase ? "Waiting for you…" : "Next", i < wz.phase ? "ok" : i === wz.phase ? "go" : "no")))
    rows.push(slider("Turning angle", "wheelRotation", 180, 1440, 10, "°"))
    pills.push(next(wz.phase < 3 ? "Skip" : "Continue"))
  } else if (n === 3) {
    const list = [["throttle", "Throttle"], ["brake", "Brake"], ["clutch", "Clutch"]]
    ask(wz.phase < 3 ? `Press the ${list[wz.phase][1].toLowerCase()} all the way down` : "Your pedals are ready", wz.phase < 2 ? "Let go of all pedals first, then press only this one." : wz.phase === 2 ? "The one on the left. Without one, go on: the game works the clutch." : "Press them to see the bars move.")
    list.forEach(([key, t], i) => rows.push(wzRow(t, i === wz.phase ? "Waiting for you…" : i > wz.phase ? "Next" : key === "clutch" && !boundTo(key) ? "None" : "✓ Set", i === wz.phase ? "go" : i < wz.phase && (key !== "clutch" || boundTo(key)) ? "ok" : "no", () => { wz.phase = i; listen() })))
    if (wz.phase === 2) pills.push(pill("No clutch pedal", "The game works the clutch", () => { wmBindings.clutch = []; wmSave(); wz.phase = 3; listen() }))
    pills.push(next(wz.phase < 3 ? "Skip" : "Continue"))
  } else if (n === 4) {
    const on = wmListen && wmListen.key, gear = /^gear/.test(on || "")
    ask(on === "shiftup" ? "Pull the paddle you shift up with" : on === "shiftdown" ? "Now the one you shift down with" : gear ? `Put the lever into ${on === "gearr" ? "reverse" : wmTarget(on).name}` : on === "handbrake" ? "Pull your handbrake" : "Your gears are ready", on ? "Or press the button you want for it." : "An H-shifter and a handbrake can be added here.")
    const said = (k) => boundTo(k) ? "✓ " + wmSourceText(boundTo(k)).what : wmDefaultText(wmTarget(k)) || "Not set"
    rows.push(wzRow("Shift up", on === "shiftup" ? "Waiting for you…" : said("shiftup"), on === "shiftup" ? "go" : boundTo("shiftup") ? "ok" : "no", () => { wz.phase = 0; listen() }), wzRow("Shift down", on === "shiftdown" ? "Waiting for you…" : said("shiftdown"), on === "shiftdown" ? "go" : boundTo("shiftdown") ? "ok" : "no", () => { wz.phase = 1; listen() }),
      wzRow("H-shifter and reverse", gear ? "Waiting for you…" : boundTo("gear1") ? "✓ " + gearsSet() : "Set up…", gear ? "go" : boundTo("gear1") ? "ok" : "no", () => { wz.phase = 2; listen() }), wzRow("Handbrake", on === "handbrake" ? "Waiting for you…" : boundTo("handbrake") ? said("handbrake") : "Set up…", on === "handbrake" ? "go" : boundTo("handbrake") ? "ok" : "no", () => { wz.phase = HANDBRAKE; listen() }))
    // (a lever has the gates it has: what comes after its last one is taken off, and reverse is next)
    if (/^gear[2-7]$/.test(on || "")) pills.push(pill("No " + wmTarget(on).name, `No ${wmTarget(on).name}: On to reverse`, () => { for (const k of GEARS.slice(GEARS.indexOf(on), -1)) wmBindings[k] = []; wmSave(); wz.phase = HANDBRAKE - 1; listen() }))
    else if (on === "gearr") pills.push(pill("No reverse", "My shifter has no gate for reverse", () => { wmBindings.gearr = []; wmSave(); wz.phase = HANDBRAKE + 1; listen() }))
    pills.push(next(on ? "Skip" : "Continue"))
  } else if (n === 5) {
    ask(wz.pulled ? "Did the wheel pull to the left?" : "Hold the wheel loosely", wz.pulled ? "" : "It pulls gently, once, for half a second.")
    if (wz.pulled) { const r = el("div", "bt"); r.append(pill("Yes, left", "The forces are the right way round", () => { wz.pulled = false; wz.said = "ok"; wheelRows() }, true), pill("No, right", "Turns the forces round", () => { change({ ffbInvert: !state.settings.ffbInvert }); wz.pulled = false; wz.said = "ok"; wheelRows() })); rows.push(r) }
    rows.push(slider("Strength", "ffbGain", 0, 100, 5, " %"), slider("Road and tires", "ffbConstant", 0, 200, 5, " %"), slider("Return to centre", "ffbSpring", 0, 200, 5, " %"))
    pills.push(pill(wz.said ? "Pull again" : "Pull", "One gentle pull to the left", pull, !wz.said && !wz.pulled), next("", !!wz.said))
  } else {
    let tip = "Turn it and press the pedals: the picture follows you."
    if (boundTo("clutch")) {
      const rygar = builtIn(MODULES[0])
      // Match gt4_wheel_rig: reverse does not count towards the two forward gates.
      if (GEARS.slice(0, -1).filter(boundTo).length < 2) tip = "For clutch control, bind at least two forward gears on an H-shifter."
      else if (!rygar.on) tip = "Turn on Rygar Edition to use Real clutch and gearbox."
      else if (rygar.off.has("gearbox")) {
        tip = "Real clutch and gearbox is off. GT4 works the clutch."
        pills.push(pill("Enable real clutch", "Turn on Real clutch and gearbox in Rygar Edition", () => {
          rygar.off.delete("gearbox")
          rygar.change({ off: rygar.off })
          wheelRows()
        }))
      } else tip = "Real clutch and gearbox is on. Clutch use depends on the car."
    }
    ask("Your wheel is ready", tip)
    rows.push(wzRow("Steering", `✓ ${set.wheelRotation}°`, "ok"), wzRow("Shifting", boundTo("gear1") ? "✓ " + gearsSet() : boundTo("shiftup") || wmDefaultText(wmTarget("shiftup")) ? "✓ Paddles" : "Not set up", boundTo("gear1") || boundTo("shiftup") || wmDefaultText(wmTarget("shiftup")) ? "ok" : "no"), wzRow("Force feedback", `✓ ${set.ffbGain} %`, "ok"))
    pills.push(pill("Start over", "Set the wheel up again", () => go("drive/wheel/1")), pill("Done", firstTime() ? "Done: On to the garage" : "Done: Back to Controls", driveDone, true))
  }
  const had = document.activeElement, where = had && [...$("s-drive").querySelectorAll("button, input")].indexOf(had)
  $("wz-rows").replaceChildren(...rows)
  $("wz-bt").replaceChildren(...pills)
  const all = [...$("s-drive").querySelectorAll("button, input")]
  if (!layer()) focusOn(where >= 0 && all[where] && had.tagName === all[where].tagName ? all[where] : $("wz-bt").querySelector(".on") || all[0], true)
}
function slider(name, id, min, max, by, unit) {
  const f = el("label", "field range-field"), s = el("span", "", name + " "), v = el("b", "", state.settings[id] + unit), i = el("input")
  s.append(v)
  Object.assign(i, { type: "range", min, max, step: by, value: state.settings[id] })
  i.setAttribute("aria-label", name)
  i.style.setProperty("--p", (i.value - min) / (max - min) * 100 + "%")
  i.oninput = () => { v.textContent = i.value + unit; wheelRows.key = ""; change({ [id]: +i.value }) }
  f.append(s, i)
  return f
}
// the wheel's own half of each step: what it does moves the step on
function listen() {
  clearTimeout(wz.timer); wz.timer = 0
  const n = step()
  if (!wmLoaded) return
  if (n === 3 && wz.phase < 3) {
    const key = ["throttle", "brake", "clutch"][wz.phase], ignore = ["throttle", "brake"].slice(0, wz.phase).map(boundTo)
    wmStartListen(wmTarget(key), false, (src) => {
      for (const other of ["brake", "clutch"]) if (other !== key && key !== "clutch" && boundTo(other) === src) { wmBindings[other] = []; wmSave() }
      wz.phase++; blip("ok"); wz.timer = setTimeout(listen, 700)
    }, ignore)
  } else if (n === 4) {
    const t = wz.phase === 0 ? "shiftup" : wz.phase === 1 ? "shiftdown" : wz.phase === HANDBRAKE ? "handbrake" : GEARS[wz.phase - 2]
    const ignore = wz.phase === 1 ? [boundTo("shiftup")] : wz.phase >= 2 && wz.phase < HANDBRAKE ? GEARS.slice(0, wz.phase - 2).map(boundTo) : []
    if (t && wz.phase <= HANDBRAKE) wmStartListen(wmTarget(t), false, () => { blip("ok"); const was = wz.phase; wz.phase = was === 1 || was >= HANDBRAKE - 1 ? HANDBRAKE + 1 : was + 1; if (wz.phase <= HANDBRAKE) wz.timer = setTimeout(listen, 500); else wheelRows() }, ignore)
    else wmListen = null
  } else wmListen = null
  wheelRows()
}
async function pull() {
  wz.pulled = true
  wheelRows()
  clearTimeout(saveTimer); saveTimer = 0
  try { state = await call("save", { settings: state.settings, shown: state.shown }); await call("wheel.pull", { device: wz.id || "" }) } catch (e) { wz.pulled = false; toast(e.message); wheelRows() }
}
// each reading of the wheel (wheelmap.js hands them on)
function wheelLive() {
  if (at("options/controls") || at("start/drive")) return
  if (!/^drive\/wheel/.test(place)) return
  // (plugged in, or found, only after the page was opened)
  if (!wmDevices.some((d) => d.id === wz.id)) { const w = wheel0() || wmDevices[0]; if (w) { wz.id = w.id; wz.base = null } }
  const n = step()
  if (n === 1) {
    for (const [id, s] of wmLive) {
      const was = wz.base && wz.base.get(id)
      if (was && [...s.b].some((b, i) => b === "1" && was.b[i] !== "1")) {
        const d = wmDevices.find((x) => x.id === id)
        if (d && (id !== wz.id || !wz.said)) { wz.id = id; wz.said = "seen"; blip("ok"); if (d.wheel) change({ wheel: d.name }) }
      }
    }
    wz.base = new Map([...wmLive].map(([id, s]) => [id, { b: s.b }]))
  } else if (n === 2 && wz.phase < 3) {
    const s = live()
    if (s) {
      const rest = s.r || []
      if (!wz.base) { wz.base = [...s.a]; wz.rest = [...rest] }
      // a wheel not touched yet reads 0 everywhere, then jumps to its real positions: not a turn (as in wmCheckListen)
      rest.forEach((r, i) => { if (wmJumped(wz.rest[i], r)) { wz.rest[i] = r; wz.base[i] = s.a[i] } })
      const moves = s.a.map((v, i) => v - wz.base[i])
      if (wz.phase === 0) {
        // (an axis resting at an end is a pedal, or unused: X too, on a wheel that steers on another)
        const i = moves.reduce((m, v, k) => Math.abs(wz.rest[k] || 0) < 28000 && (m < 0 || Math.abs(v) > Math.abs(moves[m])) ? k : m, -1)
        if (i >= 0 && Math.abs(moves[i]) > 5000) { wz.axis = i; wz.sign = moves[i] < 0 ? 1 : -1; wmBindings.steer = [`${wz.id}/a${i}${wz.sign < 0 ? "-" : ""}`]; if (i === wmSteerAxis(wz.id) && wz.sign > 0) wmBindings.steer = []; wmSave(); wz.phase = 1; blip("ok") }
      } else if (wz.phase === 1) { if (s.a[wz.axis] * wz.sign > 5000) { wz.phase = 2; blip("ok") } } else if (Math.abs(s.a[wz.axis]) < 1500) { wz.phase = 3; blip("ok") }
    }
  } else if ((n === 3 && wz.phase < 3 || n === 4 && wz.phase < 2) && !wmListen && wmLoaded && !wz.asked) { wz.asked = true; listen() }
  const steer = reading("steer"), lock = state.settings.wheelRotation / 2
  const rim = $("wz-rim"), bar = $("wz-steer")
  if (rim) rim.style.transform = `rotate(${steer * lock}deg)`
  if (bar) { bar.style.left = Math.min(50, 50 + steer * 50) + "%"; bar.style.width = Math.abs(steer * 50) + "%" }
  for (const i of [1, 2]) if ($("wz-lock" + i)) $("wz-lock" + i).textContent = lock + "°"
  for (const k of ["throttle", "brake", "clutch"]) { const b = $("wz-" + k); if (b) b.style[b.closest(".pbar") ? "height" : "width"] = reading(k) * 100 + "%" }
  wheelRows()
}

// ---- how the shell drives these screens (shell.js)

function driveEnter() {
  if (firstTime()) [...$("steps").children].forEach((e, i) => { e.className = i === 2 ? "now" : "done" })
  if (at("drive/pad")) padScreen()
  else if (at("drive/keys")) keysScreen()
  else if (/^drive\/wheel/.test(place)) { if (!wz.id) { const w = wheel0() || wmDevices[0]; wz.id = w ? w.id : null } wheelRows.key = ""; wheelScreen() }
  else return
  $("title").classList.remove("over")
}
function driveDone() {
  clearTimeout(wz.timer); wz.timer = 0
  wmListen = null
  if (firstTime()) return startDone()
  go("options/controls")
}
function driveBack() {
  clearTimeout(wz.timer); wz.timer = 0
  wmListen = null
  if (/^start/.test(place)) return startBack()
  blip("cancel")
  const n = /^drive\/wheel/.test(place) ? step() : 1
  go(n > 1 ? `drive/wheel/${n - 1}` : firstTime() ? "start/drive" : "options/controls", true)
}
function driveSide(d) {
  if (at("start/xp")) { startXp(d); return true }
  return false
}
function driveGroup(d) {
  if (at("start/xp")) return startXp(d)
  if (at("drive/pad")) { const all = [...$("pad-lay").children], n = all.findIndex((b) => b.classList.contains("on")); all[(n + d + all.length) % all.length].click() }
}
const driveKey = () => false
// (on the controller's own screen its buttons show what they are; only what moves and confirms still does so)
const padListens = () => false
function drivePad(list) {
  const marks = $("pad-jobs")
  if (!marks || !at("drive/pad")) return
  const p = list.find((x) => x.kind === padShown)
  if (list.length && !p) return padScreen()
  if (p && !layer()) for (const b of marks.children) {
    const n = SPOTS[padShown][b.dataset.button][3], [x, y, rx, ry] = p.axes
    b.classList.toggle("down", n !== undefined ? p.buttons[n] > .3 : b.dataset.button === "dpad" ? [12, 13, 14, 15].some((i) => p.buttons[i]) : b.dataset.button === "ls" ? Math.hypot(x, y) > .5 : Math.hypot(rx, ry) > .5)
  }
}
function driveKeys(n) {
  if (/^start/.test(place)) return startKeys(n)
  const out = at("drive/pad") ? [[n.l, n.r, "Layout"]] : []
  return [...out, [n.ok, "Select"], [n.back, "Back"]]
}
function driveRender() {
  if (!$("stick-box").hidden) sticksRender()
  if (at("options/controls")) deviceCards($("ctl-cards"))
  if (at("start/drive") && $("start-cards")) deviceCards($("start-cards"))
  if (at("drive/pad")) padRender()
  if (/^drive\/wheel/.test(place)) wheelRows()
}
let padsWere = ""
setInterval(() => { const now = padsNow.map((p) => p.name).join() + (wheels ? wmDevices.map((d) => d.name).join() : "?"); if (now !== padsWere) { padsWere = now; if (state) driveRender() } }, 500)
$("open-pad").onclick = () => go("drive/pad")
$("open-wizard").onclick = () => go("drive/wheel/1")
$("key-list").append(...KEYS.map(([k, t]) => { const r = el("div", "cardrow"), s = el("span", "caps"); s.append(...k.split(" ").map((x) => el("em", "", x))); r.append(el("span", "", t), s); return r }))
