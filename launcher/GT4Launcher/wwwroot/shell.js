"use strict"
// What is on the screen and how one moves about in it: with a controller first, and as well with the keyboard and the
// mouse. A place is a path: "home", "options/graphics", "options/graphics/colour"; "start/…" and "drive/…" are the screens of
// start.js and controls.js. The design is written down in docs/DESIGN-LANGUAGE.md.

const TILES = [
  ["home", "Play", "Your garage, your car and your career, and the start of the game"],
  ["ztune", "Z-tune", "Our GT Mode overhaul: its features, Spec II content, the randomizer and Rygar Edition"],
  ["campaigns", "Campaigns", "Your own GT Mode careers, and the creator that makes them"],
  ["mods", "Mods", "The mods you install"],
  ["saves", "Saves", "Memory cards, backups and cheats"],
  ["options", "Options", "The experience, graphics, sound, controls, race rules, your disc and this launcher"],
  ["report", "Report a bug", "Tell us what went wrong"],
  ["update", "Update", "Your version, the latest one and what is new in it"],
  ["exit", "Exit", "Close the launcher"],
]
const FIRST = { mods: "mods/installed" } // (a tile whose first group has a name of its own)
const BARE = ["options/graphics", "options/controls"] // a few choices on the page itself, and all the rest after its "Advanced…"
const plainOf = (p) => BARE.find((b) => p.startsWith(b + "/")) // an advanced page's simple one
const ROOMY = ["ztune", "campaigns", "mods", "saves", "options", "report"] // (what has much to show gets the whole screen, without the bar)
const PARENT = { "campaigns/creator": "campaigns" } // a page under another: not one of its groups, and back walks its own pages
let place = ""
const at = (p) => place === p
const area = (p) => p.split("/")[0]
const layoutStart = () => /^(start|drive)/.test(place)
const seen = (e) => e.getClientRects().length > 0
const wasOn = {}

// ---- going somewhere

const panelAt = (p) => document.querySelector(`#panels > [data-at="${p}"]`)
const usable = (p) => !(state.platform !== "windows" && p.classList.contains("win-only")) && !(state.platform === "mac" && p.classList.contains("not-mac"))
function groupsOf(p) {
  const b = plainOf(p)
  return [...document.querySelectorAll("#panels > [data-at]")].filter((e) => { const x = e.dataset.at; return (b ? plainOf(x) === b : area(x) === area(p) && !plainOf(x)) && !PARENT[x] && usable(e) && (x !== "options/legacy" || state.checks.specii) })
}
function go(to, quiet) {
  to = FIRST[to] || to
  if (to === "exit") return leave()
  if (to === "update" && !update) checkUpdates(true) // (GitHub wasn't reached when the launcher opened)
  if (place && document.activeElement !== document.body) wasOn[place] = document.activeElement
  if (place && !quiet) blip("ok")
  const before = place, from = document.activeElement, kind = from.classList.contains("cat") ? "cat" : from.classList.contains("t") ? "t" : ""
  place = to
  const start = /^start/.test(to), drive = /^drive/.test(to), home = to === "home"
  $("s-home").hidden = !home; $("s-start").hidden = !start; $("s-drive").hidden = !drive; $("s-set").hidden = home || start || drive
  $("bar").hidden = start || drive || !!plainOf(to) || ROOMY.includes(area(to))
  $("head-back").hidden = home || start || drive || !$("bar").hidden
  $("steps").hidden = !(start || (drive && firstTime())) || discOnly
  stepNames()
  const camp = area(to) === "campaigns"
  $("head-car").hidden = !home; $("head-xp").hidden = home || start || camp || !$("steps").hidden
  $("head-camp").hidden = !camp; $("head-camp").textContent = ""
  $("cr-foot").hidden = to !== "campaigns/creator"; $("cm-foot").hidden = to !== "campaigns"
  document.body.classList.toggle("camp", camp)
  if (!start && !drive && !home) {
    const p = panelAt(to), groups = groupsOf(to), tile = TILES.find(([k]) => k === area(to))
    for (const e of document.querySelectorAll("#panels > .panel")) e.hidden = e !== p
    $("title").textContent = plainOf(to) ? panelAt(plainOf(to)).dataset.title + ", advanced" : tile[1]
    $("body-title").textContent = p.dataset.title
    const full = p.classList.contains("full") || p.classList.contains("wide"), way = p.dataset.way || "" // (cols2, cols3: in columns; under: the help below the page; noside: none)
    $("s-set").className = "s" + (full ? " full" : "") + (p.classList.contains("plain") ? " plain" : "") + (groups.length < 2 ? " nogroups" : " withgroups") + ($("bar").hidden && !full ? " roomy" : "") + (camp ? " camp" : "") + (way ? " " + way : "")
    $("group-list").replaceChildren(...groups.map((g) => { const b = el("button", "cat" + (g === p ? " now" : ""), g.dataset.title); b.dataset.go = g.dataset.at; return b }))
    let side = null
    for (const e of document.querySelectorAll("[data-side]")) { const on = e.dataset.side.split(" ").includes(to); e.hidden = !on; if (on) side = e }
    if (side && side.parentNode !== $("side-body")) $("side-body").append(side)
    $("info").hidden = !!side
    $("side").classList.toggle("own", !!side)
    if (side) $("side").style.visibility = "" // (info() hides it where it has nothing to say)
    $("info-count").hidden = !graphicsPage()
    $("info-count").textContent = ""
    $("side-title").textContent = side ? side.dataset.title || "" : p.dataset.title
    $("side").hidden = full || way.includes("noside")
    $("panels").scrollTop = 0
    info(null)
  } else if (home) $("title").textContent = garageName()
  for (const t of $("bar").children) t.classList.toggle("now", t.dataset.go === area(to))
  lastAt = null // (another page: the pointer is put on it below, not on what lies nearest to where it was)
  entered(to, before)
  if (start) startEnter(); else if (drive) driveEnter()
  if (state) { shellRender(); homeRender() }
  // The pointer stays where the player put it: on the tile, or on the group. Only when what it was on has gone does it
  // go elsewhere: to where it was on this page the last time, or to the page's first thing in sight.
  const stay = kind === "cat" ? $("group-list").querySelector(".now") : kind === "t" ? ($("bar").hidden ? $("group-list") : $("bar")).querySelector(".now") : from
  if (!start && !drive && stay && stay !== document.body && stay.isConnected && !stay.disabled && seen(stay)) focusOn(stay, true)
  else land(start || drive ? null : wasOn[to])
}
// what a place needs fresh
function entered(to, before) {
  const wheel = ["options/controls", "options/controls/wheel", "options/controls/bindings"].includes(to) || /^drive\/(wheel|device)/.test(to) || to === "start/drive"
  wheelTab(wheel)
  rygarPage(to === "ztune/rygar")
  if (to === "saves" || to === "saves/backups") loadSaves()
  else if (to === "options/legacy" || to === "ztune" || to === "ztune/specii") loadSpecII()
  else if (to === "report") guarded(loadReport)
  else if (to === "campaigns") campaignsEnter()
  else if (to === "campaigns/creator") creatorEnter()
  else if (to === "options/sound") { gt2Status(""); loadGt2() }
  else if (to === "mods/installed") { if (!modsBusy) modsSay(""); loadMods() }
  else if (to === "home" && before) { refresh(); garageLook() }
}
// A page in columns: each heading and all that is under it is one piece, which never goes on in the next column.
for (const p of document.querySelectorAll('.panel[data-way*="cols"]')) {
  const heads = ":scope > :is(.sub-head, h3)"
  if (!p.querySelector(heads)) continue
  let piece = null
  for (const e of [...p.children]) {
    if (!piece || e.matches(".sub-head, h3")) p.append(piece = el("div", "piece"))
    piece.append(e)
  }
}
function back() {
  if (edit) { blip("cancel"); return editOff(false) }
  if (layer()) {
    if (layer().id === "rygar-warning" && $("rygar-warning-ok").disabled) return blip("disable")
    blip("cancel"); return closeLayer()
  }
  if (layoutStart()) return driveBack()
  if (at("home")) return
  blip("cancel")
  if (at("campaigns/creator")) return creatorBack()
  go(plainOf(place) || "home", true)
}
$("head-back").onclick = back
async function leave() {
  if (!await confirmBox("Are you sure?", "Any unsaved changes will be lost.", "Exit")) return
  stopSong()
  call("exit").catch(() => { })
}

// ---- boxes over the page

const LAYERS = ["picker", "confirm", "rygar-warning", "music-box", "stick-box", "module-modal", "card-modal", "convert-box", "evo-story"]
const layer = () => LAYERS.map($).find((e) => !e.hidden) || null
const under = [] // the open boxes, each with what was pointed at when it opened
function openLayer(box, on, sound) { under.push([box, document.activeElement]); box.hidden = false; blip(sound || "ok"); if (on) focusOn(on, true); else land(); keys() }
// (it makes no sound of its own: the way back's belongs to the back button alone)
function closeLayer(box = layer()) {
  if (!box || box.hidden) return
  if (box.id === "confirm" && answer) return answer(false)
  if (box.id === "rygar-warning" && $("rygar-warning-ok").disabled) return
  box.hidden = true
  if (box.id === "module-modal") moduleClosed()
  if (box.id === "rygar-warning") rygarWarningClosed()
  if (box.id === "stick-box") call("pads.fine", { on: false }).catch(() => { })
  const n = under.findIndex(([b]) => b === box), was = n < 0 ? null : under.splice(n, 1)[0][1]
  if (!layer() || layer().contains(was)) { if (was && was.isConnected && seen(was)) focusOn(was, true); else land() }
  keys()
}
// a list opens as GT4's do: over the page, with what is chosen now marked
function pickList(title, items, chosen, then) {
  $("picker-title").textContent = title
  $("picker-list").replaceChildren(...items.map((o) => {
    const b = el("button", "pick-row" + (String(o.value) === String(chosen) ? " now" : ""), o.name)
    b.onclick = () => { closeLayer(); if (String(o.value) !== String(chosen)) then(o.value) }
    return b
  }))
  openLayer($("picker"))
  const now = $("picker-list").querySelector(".now")
  if (now) focusOn(now, true)
}
function pick(select) {
  if (select.disabled) return blip("disable")
  if (select.dataset.why) return whyNot(select)
  pickList(titleOf(select), [...select.options].filter((o) => !o.hidden).map((o) => ({ value: o.value, name: o.textContent })), select.value, (v) => { select.value = v; select.dispatchEvent(new Event("change")) })
}
// What is greyed (app.js, block) can be pointed at like anything else. Chosen, it says why it can't be changed now.
function whyNot(e) { if (!layer() || layer().id !== "confirm") askBox(e.getAttribute("aria-label") || titleOf(e), e.dataset.why, "OK", { say: true }) }
const greyed = (e) => e.target.closest && e.target.closest("[data-why]")
document.addEventListener("click", (e) => { const g = greyed(e); if (g) { e.preventDefault(); e.stopImmediatePropagation(); whyNot(g) } }, true)
document.addEventListener("input", (e) => { if (greyed(e)) { e.stopImmediatePropagation(); render() } }, true)
document.addEventListener("mousedown", (e) => {
  if (greyed(e)) return e.preventDefault() // (its click says why)
  const s = e.target.closest && e.target.closest("select")
  if (s) { e.preventDefault(); if (!e.button) pick(s) }
}, true)
document.addEventListener("click", (e) => { if (LAYERS.includes(e.target.id) && e.target.id !== "confirm" && e.target.id !== "rygar-warning") closeLayer() })

// ---- the pointer

const REACH = "button, select, input, textarea"
const scope = () => layer() || document.body
const stops = () => [...scope().querySelectorAll(REACH)].filter((e) => !e.disabled && e.tabIndex >= 0 && seen(e) && e.type !== "hidden")
function focusOn(e, quiet) {
  if (!e) return
  e.focus({ preventScroll: true })
  const box = e.closest(".scroll, .dialog, .dialog .module-rows")
  if (box) {
    const row = (e.closest(".toggle-row, .field, .item, .wm-row, .module-option, .gauge") || e).getBoundingClientRect(), b = box.getBoundingClientRect(), room = rem(3)
    if (row.top < b.top + room) box.scrollTop -= b.top + room - row.top
    else if (row.bottom > b.bottom - room) box.scrollTop += row.bottom - (b.bottom - room)
  }
  if (!document.hasFocus()) { about(e); cursor() } // (no focusin then)
  if (!quiet) blip("cursor")
}
const rem = (n) => n * parseFloat(getComputedStyle(document.documentElement).fontSize)
// the first thing of a page: its own rows before the groups and the bar
function land(e) {
  if (e && e.isConnected && !e.disabled && seen(e) && scope().contains(e)) return focusOn(e, true)
  const all = stops(), box = layer()
  if (box) return focusOn(all.find((x) => x.classList.contains("now")) || (box.id === "confirm" ? $("confirm-yes") : all.find((x) => !x.classList.contains("close"))) || all[0], true)
  const first = all.filter((x) => x.closest("#panels")).find((x) => out(x) <= 0)
  const own = layoutStart() ? all.find((x) => x.matches(".pill.on")) || all.find((x) => x.classList.contains("on") && !x.closest(".head, .help")) || all.find((x) => !x.closest(".head, .help")) : at("home") ? [$("launch")].find((x) => !x.disabled) : all.find((x) => x.matches(".xp-row.now")) || first || all.find((x) => x.matches(".cat.now"))
  focusOn(own || all.find((x) => x.closest("#bar")) || all[0], true)
  if (own && own.closest("#panels") && !own.classList.contains("now")) { $("panels").scrollTop = 0; cursor() } // (a page opens at its top)
}
// What was pointed at can go away or be switched off under the pointer: then it points at what is nearest to there.
let lastAt = null
function keepPointing() {
  const e = document.activeElement
  if (!document.body.classList.contains("keys") || !lastAt || e !== document.body && e.isConnected && !e.disabled && seen(e) && scope().contains(e)) return
  const far = (x) => { const r = x.getBoundingClientRect(); return Math.abs(r.left + r.width / 2 - lastAt[0]) + 2 * Math.abs(r.top + r.height / 2 - lastAt[1]) }
  const all = stops().filter((x) => !out(x)).sort((a, b) => far(a) - far(b))
  if (all.length) focusOn(all[0], true)
}
// how far a thing is out of the part of its page that shows: below (more than 0) or above it
function out(e) {
  const box = e.closest && e.closest(".scroll")
  if (!box) return 0
  const b = box.getBoundingClientRect(), r = e.getBoundingClientRect(), room = rem(2)
  return r.top > b.bottom - room ? r.top - b.bottom + room : r.bottom < b.top + room ? r.bottom - b.top - room : 0
}
function move(dx, dy) {
  const from = document.activeElement, all = stops()
  if (!all.includes(from)) return land()
  // (a slider of the creator's is its whole row: it sits at the right, and going down would step over it)
  const rect = (e) => (e.closest("#cr-rows .cr-row.slider") || e).getBoundingClientRect()
  const a = rect(from), home = from.closest(".scroll"), away = !!out(from) // (scrolled away from with the stick: the view comes back to the pointer)
  // (beside: only what is on the same line)
  const best = (list, beside) => {
    let found = null, least = Infinity
    for (const e of list) {
      if (e === from) continue
      const b = rect(e)
      const ahead = dx ? (dx > 0 ? b.left - a.right : a.left - b.right) : dy > 0 ? b.top - a.bottom : a.top - b.bottom
      if (ahead < -2) continue
      const aside = dx ? Math.max(0, b.top - a.bottom, a.top - b.bottom) : Math.max(0, b.left - a.right, a.left - b.right)
      if (beside && aside) continue
      const middle = dx ? Math.abs(b.top + b.height / 2 - a.top - a.height / 2) : Math.abs(b.left + b.width / 2 - a.left - a.width / 2)
      const far = ahead + aside * 3 + middle * .2
      if (far < least) { least = far; found = e }
    }
    return found
  }
  const shows = (e) => {
    const box = e.closest(".scroll")
    if (!box || box === home) return !box
    const b = box.getBoundingClientRect(), r = e.getBoundingClientRect()
    return r.bottom > b.top + 2 && r.top < b.bottom - 2
  }
  // the list of groups is what is to the left of a page, and the row one came from is what is to the right of the list
  const list = !layer() && !$("s-set").hidden && $("group-list").querySelector(".now"), inPage = from.closest("#panels")
  const inside = home && best(all.filter((e) => e.closest(".scroll") === home), !!dx)
  // back from a campaign's buttons: to the campaign they belong to, not to whichever row is level with them
  if (dx < 0 && at("campaigns") && from.closest("#cm-side") && !inside) { const row = $("cm-rows").querySelector(".cm-row.on"); if (row) return focusOn(row) }
  if (dx < 0 && inPage && !inside && list && seen(list)) { leftAt = from; return focusOn(list) }
  if (dx > 0 && from.classList.contains("cat")) return intoPage()
  if (dy < 0 && from.classList.contains("t") && list && seen(list)) return focusOn(list)
  // words between here and there, above the first row or under the last one: they are read first
  const more = home && dy && (dy < 0 ? home.scrollTop > 1 : home.scrollTop + home.clientHeight < home.scrollHeight - 1)
  if (more && !away && (!inside || Math.abs(out(inside)) > rem(12))) return home.scrollBy(0, dy * rem(12))
  if (more && !inside) return focusOn(from)
  const next = inside || best(all.filter((e) => shows(e) && !(dy && inPage && e.classList.contains("cat")))) // (the groups are beside a page, not above it)
  if (next) return focusOn(next.classList.contains("cat") && !from.classList.contains("cat") ? list || next : next.classList.contains("t") && !from.classList.contains("t") && !at("home") ? $("bar").querySelector(".now") || next : next)
}
// The right stick and Page Up and Down look about in a page; the pointer stays where it is until it is moved.
const canScroll = (e) => e && seen(e) && e.scrollHeight > e.clientHeight + 2
function scrollPage() {
  const from = document.activeElement
  return [from.closest(".scroll, .module-rows, .dialog"), ...(layer() ? layer().querySelectorAll(".scroll, .module-rows, .dialog") : layoutStart() ? $(at("start/disc") ? "s-start" : "s-drive").querySelectorAll(".scroll") : at("home") ? [] : [$("panels"), $("side-body")])].find(canScroll)
}
let leftAt = null
// from the groups or the bar into the page: to the row one came from, else the first in sight
function intoPage() {
  const page = stops().filter((e) => e.closest("#panels")), to = page.includes(leftAt) ? leftAt : page.find((e) => e.matches(".xp-row.now")) || page.find((e) => !out(e)) || page[0]
  if (to) return focusOn(to)
  const box = $("panels")
  if (box.scrollHeight > box.clientHeight + 2) return box.scrollBy(0, rem(24)) // (only words: they are read)
  blip("disable")
}
// The arrows only ever move. A slider is chosen first: then they change it, until it is kept or put back.
let edit = null
const editing = () => { if (edit && !edit.e.isConnected) { const e = document.activeElement; if (e.type === "range") edit.e = e; else editEnd() } return edit && edit.e } // (a wheel's pages are drawn anew as they change)
function editEnd() { edit = null; for (const e of document.querySelectorAll("[data-end]")) delete e.dataset.end; document.body.classList.remove("editing"); $("edit").hidden = true; keys() }
function editOn(e) { edit = { e, was: e.value }; document.body.classList.add("editing"); blip("ok"); keys(); editShow() }
// While it is being changed the slider has an arrow at each of its ends (app.css), and what isn't being changed steps back.
function editShow() {
  const e = editing(), box = $("edit")
  box.hidden = !e
  if (!e) return
  e.style.setProperty("--n", (e.value - e.min) / (e.max - e.min))
  e.dataset.end = +e.value <= +e.min ? "less" : +e.value >= +e.max ? "more" : ""
  const r = (e.closest(".stick") || e.closest(".toggle-row, .field, .module-option") || e).getBoundingClientRect(), p = box.getBoundingClientRect()
  Object.assign(box.firstChild.style, { left: r.left - p.left + "px", top: r.top - p.top + "px", width: r.width + "px", height: r.height + "px" })
}
// (the arrow that was pressed lights up for a moment)
function editPush(e, way) { e.dataset.push = way; clearTimeout(editPush.timer); editPush.timer = setTimeout(() => { delete e.dataset.push }, 130) }
function editOff(keep) {
  const e = editing(), was = edit && edit.was
  editEnd()
  if (e && !keep && e.value !== was) { e.value = was; e.dispatchEvent(new Event("input", { bubbles: true })) }
}
function arrow(dx, dy) {
  const e = editing()
  if (e) {
    const was = e.value
    if ((dx || -dy) > 0) e.stepUp(); else e.stepDown()
    if (e.value === was) return blip("disable")
    e.dispatchEvent(new Event("input", { bubbles: true }))
    editPush(editing() || e, (dx || -dy) > 0 ? "more" : "less")
    editShow()
    return blip("cursor")
  }
  if (dx && layoutStart() && !layer() && driveSide(dx)) return
  move(dx, dy)
}
function press() {
  const e = document.activeElement
  if (layer() && (!e || !layer().contains(e))) return land()
  if (out(e)) return focusOn(e, true)
  if (e.dataset.why) return whyNot(e)
  if (e.tagName === "SELECT") return pick(e)
  if (e.type === "range") { if (!editing()) return editOn(e); blip("ok"); return editOff(true) }
  if (e.tagName === "BUTTON" || e.type === "checkbox") return e.click()
  if (!e || e === document.body) land()
}
function group(d) {
  if (layer() || editing() || PARENT[place]) return
  if (layoutStart()) return driveGroup(d)
  const list = groupsOf(place).map((e) => e.dataset.at)
  if (list.length > 1) return go(list[(list.indexOf(place) + d + list.length) % list.length])
  const tiles = [...$("bar").children].filter((t) => !t.dataset.why && t.dataset.go !== "exit").map((t) => t.dataset.go)
  go(tiles[(tiles.indexOf(area(place)) + d + tiles.length) % tiles.length])
}
const song = () => { if (!$("mus").hidden && !layer()) $("mus").click() }

document.addEventListener("click", (e) => {
  const b = e.target.closest && e.target.closest("button")
  if (!b || b.disabled) return
  if (using !== "mouse" && b.matches(".cat.now, .t.now") && !at("home")) return intoPage() // (chosen again)
  if (b.dataset.go) return go(b.dataset.go)
  if (b.id === "head-back") return // (back has a sound of its own)
  blip("ok")
})

// ---- keyboard, controller, mouse: the last one used says which signs the help bar shows

let using = "", padKind = "xb"
function use(what, kind) {
  if (kind) padKind = kind
  const now = what === "pad" ? padKind : what
  if (using === now) return
  using = now
  document.body.classList.toggle("keys", what !== "mouse")
  document.body.classList.toggle("mouse", what === "mouse")
  keys()
  if (what !== "mouse" && document.activeElement === document.body) land()
  cursor()
}
document.addEventListener("keydown", (e) => {
  if (e.defaultPrevented || (wmListen && wmPageShown()) || e.ctrlKey || e.altKey || e.metaKey) return
  const t = e.target, typing = t.tagName === "TEXTAREA" || (t.tagName === "INPUT" && t.type !== "range" && t.type !== "checkbox")
  const d = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key]
  if (typing && t.dataset.why && (e.key === "Enter" || e.key.length === 1)) { e.preventDefault(); return whyNot(t) }
  if (typing && (t.tagName === "TEXTAREA" ? e.key !== "Escape" : !["ArrowUp", "ArrowDown", "Escape"].includes(e.key))) return
  if (driveKey(e)) return e.preventDefault()
  if (d) { e.preventDefault(); use("board"); return arrow(...d) }
  if (e.key === "Escape") { e.preventDefault(); use("board"); return typing ? t.blur() || land() : back() }
  if (e.key === "Enter" || e.key === " ") { e.preventDefault(); use("board"); return e.repeat ? undefined : press() }
  if (typing) return
  if (e.key === "PageUp" || e.key === "PageDown") { e.preventDefault(); use("board"); const p = !edit && scrollPage(); if (p) p.scrollBy(0, (e.key === "PageUp" ? -.8 : .8) * p.clientHeight); return }
  const k = e.key.toLowerCase()
  if (k === "x") { use("board"); creatorOther() } else if (k === "q" || k === "e") { use("board"); group(k === "q" ? -1 : 1) } else if (k === "m") { use("board"); song() } else if (e.key === "Tab") use("board")
})
let mouseAt = null // (a window that opens under a resting mouse is told where it is: that is no move)
document.addEventListener("mousedown", () => use("mouse"))
// The right button goes back, as Esc does; not while a control waits for the button to bind (wheelmap.js), which it can be.
let rightBack = false
document.addEventListener("mousedown", (e) => { if (e.button === 2) rightBack = !(wmListen && wmPageShown()) }, true)
document.addEventListener("mouseup", (e) => { if (e.button === 2 && rightBack) { rightBack = false; back() } })
document.addEventListener("contextmenu", (e) => e.preventDefault())
document.addEventListener("mousemove", (e) => {
  if (!mouseAt) mouseAt = [e.screenX, e.screenY]
  if (Math.abs(e.screenX - mouseAt[0]) + Math.abs(e.screenY - mouseAt[1]) < 4) return
  mouseAt = [e.screenX, e.screenY]
  use("mouse")
})
let hovered = null
document.addEventListener("mouseover", (e) => {
  if (using !== "mouse" || !e.target.closest) return
  const b = e.target.closest("button, select, input[type=range], .toggle-row, .field")
  if (b === hovered) return
  hovered = b
  if (b && !b.disabled && b.matches("button, select, input[type=range]")) blip("cursor")
  about(b || document.activeElement)
})
document.addEventListener("focusin", (e) => { if (edit && editing() !== e.target) editEnd(); about(e.target); cursor(); if (edit === null) keys() })
document.addEventListener("scroll", () => cursor(), true)
// (another width of the letters or the window: other lines, and what is pointed at may have moved off its list)
const settle = () => { const e = document.activeElement; if (e && e !== document.body && !layer()) e.scrollIntoView({ block: "nearest" }); cursor() }
addEventListener("resize", settle)
document.fonts.ready.then(settle)

// a controller as the Gamepad API gives it, from the page itself (WebView2) or the launcher (Linux: Pads.cs)
let padsNow = [], fromHost = false
events.pads = (list) => { fromHost = true; padsNow = list.map((p) => ({ ...p, kind: p.vendor === 0x054c ? "ps" : "xb" })); padTick() }
function readPads() {
  if (fromHost || !navigator.getGamepads) return
  padsNow = [...navigator.getGamepads()].filter((p) => p && p.mapping === "standard").map((p) => ({
    name: p.id.replace(/\s*\(.*$/, ""), kind: /054c|dualsense|dualshock|playstation|wireless controller/i.test(p.id) ? "ps" : "xb", axes: [...p.axes], buttons: p.buttons.map((b) => b.value),
  }))
}
const held = {} // button → when it is said again
const PAD = { 0: press, 1: back, 2: () => creatorOther(), 4: () => group(-1), 5: () => group(1), 9: () => at("home") && !layer() && $("launch").click(), 10: song, 12: () => arrow(0, -1), 13: () => arrow(0, 1), 14: () => arrow(-1, 0), 15: () => arrow(1, 0) }
// at once when the launcher says something changed, and every few milliseconds for what is held down
setInterval(() => { readPads(); padTick() }, 10)
const look = { rest: 0, at: 0 }
function lookAbout(v, now) {
  const time = Math.min(50, now - look.at)
  look.at = now
  const p = Math.abs(v) > .2 && !edit ? scrollPage() : null
  if (!p) { look.rest = 0; return }
  look.rest += (v - Math.sign(v) * .2) / .8 * Math.abs(v) * rem(.19) * time
  const by = Math.trunc(look.rest)
  look.rest -= by
  if (by) p.scrollTop += by
}
function padTick(wheelMuted) {
  const trying = layer() === $("stick-box") // (the sticks are being tried there: only the D-pad moves)
  const now = performance.now(), front = document.hasFocus()
  const down = new Set()
  let view = 0, stickKind = null
  for (const p of padsNow) {
    p.buttons.forEach((v, i) => { if (v > .5) down.add(i) })
    const [x, y] = p.axes
    if (trying) {
      if (p.axes.some((v) => Math.abs(v) > .6)) stickKind = p.kind
    } else {
      if (Math.abs(x) > .6 && Math.abs(x) > Math.abs(y)) down.add(x < 0 ? 14 : 15)
      else if (Math.abs(y) > .6) down.add(y < 0 ? 12 : 13)
      if (Math.abs(p.axes[3]) > Math.max(.2, Math.abs(view))) {
        view = p.axes[3]
        stickKind = p.kind
      }
    }
    if (front && down.size && !held.any) use("pad", p.kind)
  }
  // A fresh push takes over from the mouse. Keep the finer scroll range once the pad is in use.
  if (!stickKind) held.stick = false
  else if (!held.stick) {
    held.stick = trying || Math.abs(view) > .6
    if (front && (held.stick || using !== "mouse")) use("pad", stickKind)
  }
  const wDown = typeof wheelNavButtons === "function" ? wheelNavButtons() : new Set()
  const wMuted = !!wheelMuted || !!wmListen || (at("drive/wheel/1") && !wz.said)
  if (!wMuted && wDown.size) {
    for (const i of wDown) down.add(i)
    if (front && !held.any) use("pad", "ps")
  }
  held.any = down.size > 0 || (wMuted && wDown.size > 0)
  if (front) { drivePad(padsNow); lookAbout(using === "mouse" ? 0 : view, now) }
  for (const k of Object.keys(PAD)) {
    const i = +k
    if (wMuted && wDown.has(i) && !down.has(i)) { held[i] = held[i] || Infinity; continue }
    if (!down.has(i)) { delete held[i]; continue }
    if (!front || (held[i] && (i < 12 || now < held[i]))) { held[i] = held[i] || Infinity; continue }
    held[i] = now + (held[i] ? 100 : 333) // (as GT4: after 20 of its pictures, then every 6)
    if (!padListens(i)) PAD[i]()
  }
}

// ---- the arrow, the help bar and the panel on the right

// GT4's own glides: each sixtieth of a second it goes 15 % of the way that is left. What it points at is lit at once,
// fades and comes back, 32 such pictures from one time to the next. (Both measured in the game's menus.)
// On Linux WebKit draws without the graphics card. There a page that changes at the screen's own beat, or at two beats
// of its own, shows a press two pictures later than one that changes at one slightly slower beat: so both share a timer.
const glide = { x: 0, y: 0, toX: 0, toY: 0, last: 0, there: false, beat: 0, count: 0, lit: null, since: 0 }
const slowBeat = () => !!state && state.platform === "linux", calm = matchMedia("(prefers-reduced-motion: reduce)")
const lightOf = (e) => e.closest(".toggle-row, .field, .item, .module-option") || e
function beat() {
  const now = performance.now(), c = $("cur"), e = document.activeElement
  if (!glide.there || document.hidden || !document.hasFocus()) { // nothing to do until it is seen again
    if (slowBeat()) clearInterval(glide.beat)
    glide.beat = 0
    if (glide.lit) glide.lit.style.removeProperty("--lit")
    glide.lit = null
    if (!glide.there) return
    glide.x = glide.toX; glide.y = glide.toY; glide.moved = true
  } else if (!slowBeat()) glide.beat = requestAnimationFrame(beat)
  if (!$("stick-box").hidden) sticksShow()
  if (glide.x !== glide.toX || glide.y !== glide.toY || glide.moved) {
    const left = calm.matches ? 0 : .85 ** (Math.min(100, Math.max(6, now - glide.last)) * .06)
    glide.x = glide.toX + (glide.x - glide.toX) * left
    glide.y = glide.toY + (glide.y - glide.toY) * left
    if (Math.abs(glide.x - glide.toX) + Math.abs(glide.y - glide.toY) < 1) { glide.x = glide.toX; glide.y = glide.toY }
    glide.moved = false
    c.style.transform = `translate(${glide.x}px, ${glide.y}px)`
  }
  glide.last = now
  if (!glide.beat || calm.matches || ++glide.count % 2) return
  const on = lightOf(e)
  if (on !== glide.lit) { if (glide.lit) glide.lit.style.removeProperty("--lit"); glide.lit = on; glide.since = now }
  const part = (now - glide.since) / 533.3 % 1
  on.style.setProperty("--lit", (1 - .7 * (part < .5 ? part * 2 : 2 - part * 2)).toFixed(2))
}
function cursor() {
  if (edit) editShow()
  const e = document.activeElement, c = $("cur")
  const hide = !document.body.classList.contains("keys") || !e || e === document.body || !seen(e)
  if (c.hidden !== hide) c.hidden = hide
  if (hide) { glide.there = false; return }
  const r = e.getBoundingClientRect()
  glide.toX = Math.round(Math.min(r.right - rem(e.classList.contains("t") ? 7 : 3.4), innerWidth - rem(6)))
  // (scrolled out of its list, it waits at the list's edge)
  const box = e.closest(".scroll"), b = box && box.getBoundingClientRect(), low = b ? Math.min(innerHeight - rem(7), b.bottom - rem(3)) : innerHeight - rem(7)
  glide.toY = Math.round(Math.max(b ? b.top - rem(1) : 0, Math.min(r.top + Math.min(r.height * .55, rem(16)), low)))
  lastAt = [r.left + r.width / 2, r.top + r.height / 2]
  if (!glide.there) { glide.there = glide.moved = true; glide.x = glide.toX; glide.y = glide.toY }
  if (!glide.beat) { glide.last = performance.now(); glide.beat = slowBeat() ? setInterval(beat, 17) : requestAnimationFrame(beat); if (!document.hasFocus()) beat() }
}
addEventListener("focus", () => cursor())
const rowOf = (e) => e && e.closest && (e.closest(".toggle-row, .field, .module-option") || e.closest("[data-tip]"))
function titleOf(e) {
  const dial = e && e.closest && e.closest(".gauge")
  if (dial) return dial.querySelector(".gauge-name").textContent
  const row = rowOf(e), t = row && (row.querySelector(".toggle-title") || (row.matches(".field, .module-option") && row.querySelector("span")))
  if (t) return [...t.childNodes].filter((n) => n.nodeType === 3).map((n) => n.data).join("").trim()
  return e ? (e.getAttribute("aria-label") || e.textContent || "").trim() : ""
}
let aboutNow = null
function about(e) {
  aboutNow = e
  const row = rowOf(e), helped = e && e.closest && e.closest("[data-help]")
  const sub = row && row.querySelector(".toggle-sub, .gauge-about"), name = titleOf(e)
  $("help").textContent = helped ? helped.dataset.help : !e || e === document.body || layer() ? "" : name && sub && sub.textContent ? `${name}: ${sub.textContent}`.length < 56 ? `${name}: ${sub.textContent}` : name : name
  const x = e && e.closest && (e.closest(".xp-row") || e.id === "head-xp" && { dataset: { xp: experience().key } })
  if (!layoutStart() && !at("home") && !layer()) x ? infoXp(x.dataset.xp) : info(row && row.closest("#panels") ? row : null, name, e.dataset.tip)
}
const nameOf = (id, v) => {
  const c = $(id)
  if (!c) return ""
  if (c.classList.contains("switch")) return v ? "On" : "Off"
  if (c.tagName === "SELECT") { const o = [...c.options].find((x) => x.value === String(v)); return o ? o.textContent : "" }
  return c.type !== "range" ? String(v) : !v ? "Off" : +c.max <= 1 ? Math.round(v * 100) + "%" : String(v)
}
function info(row, name, tip) {
  const p = panelAt(place), x = experience(), box = $("info"), key = row && row.querySelector("[id]:is(select, .switch, input)")
  $("info-text").textContent = row ? tip || row.dataset.tip || (row.querySelector(".toggle-sub") || {}).textContent || "" : ""
  if (box.hidden) return
  $("side-title").textContent = row ? name : p.dataset.title
  const patch = x.patch, line = $("info-xp")
  line.replaceChildren()
  const dial = row && row.closest("#raceGauge")
  if (key && patch && key.id in patch && nameOf(key.id, patch[key.id])) line.append(`${x.name} uses `, el("b", "", nameOf(key.id, patch[key.id])))
  infoPic(row && row.dataset.pic ? `${row.dataset.pic}.jpg` : "")
  viewShow(dial ? "raceGauge" : key ? key.dataset.same || key.id : "", dial ? row.dataset.value : "")
  fits()
}
function infoPic(pic) { if (!pic) $("info-pic").removeAttribute("src"); else if ($("info-pic").getAttribute("src") !== pic) $("info-pic").src = pic }
// beside the graphics options: the picture they draw, all of them together (preview.js). An option that is seen better from close
// by has a second one, close up; where a long text leaves room for one only, that is the one.
const CLOSE = ["quality", "resolution", "renderScale", "carDetail", "clarity", "deflicker", "sharpTextures", "sharpUi", "raceGauge", "texturePacks", "oldRenderer"]
let viewRow = "", viewDial = ""
function viewShow(id, dial) {
  if (id !== undefined) { viewRow = id; viewDial = dial || "" }
  $("info-view").hidden = !graphicsPage()
  if (!graphicsPage()) return
  $("info-now").textContent = previewWords(state.settings, viewRow)
  previewShow(viewRow, viewDial)
}
const graphicsPage = () => place.startsWith("options/graphics")
// a long text in smaller letters: nobody should have to scroll it. The picture gives way to it, and is never gone.
function fits() {
  const box = $("info"), body = $("side-body")
  $("side").style.visibility = $("info-text").textContent || $("info-pic").hasAttribute("src") || !$("info-view").hidden ? "" : "hidden"
  const close = CLOSE.includes(viewRow)
  for (const way of $("info-view").hidden ? ["", "long"] : !close ? ["v-one v-far", "long v-one v-far"] : ["", ...(["raceGauge", ...GROUND].includes(viewRow) ? [] : ["v-strip"]), "v-one v-close", "long v-one v-close"]) {
    box.className = way
    if (body.scrollHeight <= body.clientHeight + 2) break
  }
}
function infoXp(key) {
  if ($("info").hidden) return // (a page with a panel of its own)
  const x = XP[key], line = $("info-xp")
  $("side-title").textContent = x.name
  $("info-text").textContent = ""
  $("info-view").hidden = true
  line.replaceChildren(...x.facts.map(([k, v]) => { const d = el("div", "", k + " "); d.append(el("b", "", v)); return d }))
  infoPic(`x_${key}.jpg`)
  fits()
}
const SIGN = {
  o: '<svg viewBox="0 0 17 17"><circle cx="8.5" cy="8.5" r="6.8" fill="none" stroke="#ddd" stroke-width="2.4"/></svg>', x: '<svg viewBox="0 0 17 17"><path d="M3 3l11 11M14 3L3 14" stroke="#ddd" stroke-width="2.4" fill="none"/></svg>',
}
SIGN.sq = '<svg viewBox="0 0 17 17"><path d="M3 3h11v11H3z" fill="none" stroke="#ddd" stroke-width="2.4"/></svg>'
SIGN.look = '<svg viewBox="0 0 17 17"><path d="M8.5 0l3.4 4H5.100zM8.500 17l3.4-4H5.100z" fill="#ddd"/><circle cx="8.500" cy="8.500" r="3.400" fill="none" stroke="#ddd" stroke-width="1.8"/></svg>'
const NAMES = { ps: { ok: SIGN.x, back: SIGN.o, other: SIGN.sq, l: "L1", r: "R1", look: ["R", SIGN.look], music: "L3", side: "◀▶" }, xb: { ok: "A", back: "B", other: "X", l: "LB", r: "RB", look: ["RS", SIGN.look], music: "LS", side: "◀▶" }, board: { ok: "Enter", back: "Esc", other: "X", l: "Q", r: "E", look: ["PgUp", "PgDn"], music: "M", side: "◀▶" } }
function keySign(...signs) {
  const k = el("span", "k")
  for (const s of signs.slice(0, -1)) { const e = el("em", /^[A-Z][A-Za-z0-9]+$/.test(s) ? "p" : ""); e.innerHTML = s; k.append(e) }
  k.append(signs.at(-1))
  return k
}
function keys() {
  const n = NAMES[using === "mouse" || !using ? "board" : using], out = []
  const key = (...signs) => out.push(keySign(...signs))
  const custom = layoutStart() && !layer() && !edit ? driveKeys(n) : null
  if (custom) custom.forEach((k) => key(...k))
  else {
    if (!layer() && !at("home") && !edit) groupsOf(place).length > 1 ? key(n.l, n.r, "Group") : $("bar").hidden || key(n.l, n.r, "Page")
    if (!edit && scrollPage()) key(...n.look, "Scroll")
    if (edit) { key(n.side, "Change"); key(n.ok, "Keep"); key(n.back, "Undo") } else {
      const locked = layer() && layer().id === "rygar-warning" && $("rygar-warning-ok").disabled
      if (!locked) key(n.ok, document.activeElement.type === "range" ? "Adjust" : "Select")
      const other = !layer() && creatorOtherHint()
      if (other) key(n.other, other)
      if ((!at("home") || layer()) && !locked) key(n.back, layer() ? "Close" : plainOf(place) || PARENT[place] ? "Back" : "Play")
    }
  }
  const now = out.map((k) => k.innerHTML).join()
  if (keys.shown === now + n.music) return
  keys.shown = now + n.music
  $("keys").replaceChildren(...out)
  $("mus-key").textContent = n.music
}

// ---- the experience: what was chosen, and what has been changed since

const XP = {
  original: { name: "Original", about: "Gran Turismo 4 as it was on the PlayStation 2 in 2005: the same picture, the same feel, nothing added.", facts: [["Picture", "640 × 448, 4:3"], ["Physics", "60 Hz"], ["Content", "GT4"]] },
  original_hd: { name: "Original HD", about: "The original look and rules, drawn at the full resolution of your screen.", facts: [["Picture", "Your screen's, 4:3"], ["Physics", "60 Hz"], ["Content", "GT4"]] },
  enhanced: { name: "Enhanced", about: "The game you remember, at its best on a modern screen: widescreen, sharper menus, smoother motion and finer handling.", facts: [["Picture", "Your screen's, widescreen"], ["Physics", "360 Hz"], ["Content", "GT4"]] },
  ztune: { name: "Z-Tune", about: "Spec II reimagined: a deeper career, rebuilt for this PC port and free of the PlayStation 2's limits. New parts, hidden cars, an auction, car damage, and championships you build yourself.", facts: [["Picture", "Enhanced"], ["Physics", "360 Hz"], ["Content", "GT4 and Z-tune"]] },
}
function experience() {
  const s = state ? state.settings : {}, key = s.profile === "original" || s.profile === "original_hd" ? s.profile : s.vspec ? "ztune" : "enhanced"
  const x = state && (state.options.experiences || []).find((e) => e.key === key)
  return { key, ...XP[key], patch: x ? x.patch : null }
}
const changedKeys = () => { const p = experience().patch; return p ? Object.keys(p).filter((k) => state.settings[k] !== p[k]) : [] }
const chooseXp = (key) => { const x = state.options.experiences.find((e) => e.key === key); if (x) change(x.patch) }

// ---- Graphics' first page: a few choices that each set several things

const QUALITY = [
  ["PlayStation 2", { renderScale: 1, nativeLines: false, sceneLines: 1, msaa: 0, sharpTextures: false, clarity: false, carDetail: "original" }], ["Medium", { renderScale: 0, nativeLines: true, sceneLines: 1, msaa: 0, sharpTextures: false, clarity: true, carDetail: "original" }],
  ["High", { renderScale: 0, nativeLines: true, sceneLines: 1, msaa: 0, sharpTextures: false, clarity: true, carDetail: "high" }], ["Ultra", { renderScale: 0, nativeLines: true, sceneLines: 1, msaa: 4, sharpTextures: true, clarity: true, carDetail: "ultra" }],
]
function choice(id, list) {
  const now = list.findIndex(([, p]) => Object.entries(p).every(([k, v]) => state.settings[k] === v))
  fill($(id), [...list.map(([name], i) => ({ value: i, name })), ...(now < 0 ? [{ value: -1, name: "Custom" }] : [])], now)
  $(id).onchange = (e) => { if (list[+e.target.value]) change(list[+e.target.value][1]) }
}
for (const s of document.querySelectorAll("[data-same]")) s.onchange = () => {
  const real = $(s.dataset.same)
  if (real.tagName !== "SELECT") return real.click()
  real.value = s.value
  real.dispatchEvent(new Event("change"))
}

// ---- drawn with the settings (app.js, render)

function shellRender() {
  if (!state) return
  const x = experience(), ready = !!(update && update.available)
  $("head-xp-name").textContent = x.name
  const tile = $("bar").querySelector('[data-go="update"]')
  if (tile) {
    tile.dataset.help = ready ? `Update: Version ${update.latest} is ready. You have ${versionName(update.installed)}` : update && update.latest ? `Update: You have the latest version, ${versionName(update.installed)}. See what is new in it` : "Update: Your version, the latest one and what is new in it"
    if (ready === !tile.querySelector(".badge")) ready ? tile.append(el("div", "badge", "1")) : tile.querySelector(".badge").remove()
  }
  choice("quality", QUALITY)
  for (const s of document.querySelectorAll("[data-same]")) {
    const real = $(s.dataset.same)
    if (real.tagName === "SELECT") fill(s, [...real.options].map((o) => ({ value: o.value, name: o.textContent })), real.value)
    else fill(s, [{ value: 0, name: "Off" }, { value: 1, name: "On" }], real.classList.contains("on") ? 1 : 0)
    block(s, real.dataset.why)
  }
  for (const r of document.querySelectorAll("input[type=range]")) r.style.setProperty("--p", (r.value - r.min) / (r.max - r.min) * 100 + "%")
  fill($("launcherWindow"), [{ value: "auto", name: "Automatic" }, { value: "full", name: "Fullscreen" }, { value: "window", name: "Window" }], state.settings.launcherWindow)
  $("about-version").textContent = "Version " + versionName(state.version)
  xpList()
  const changed = changedKeys()
  for (const e of document.querySelectorAll("#panels .changed")) e.classList.remove("changed")
  for (const k of changed) { const c = $(k), row = c && c.closest("#panels .toggle-row, #panels .field"); if (row) row.classList.add("changed") }
  block($("gfx-reset"), !changed.length && `Everything is as ${x.name} has it already.`)
  $("info-count").hidden = !graphicsPage() // (always there, so that nothing moves as the first choice is made)
  $("info-count").textContent = changed.length ? `${changed.length} changed from ${x.name}` : `As ${x.name} has it`
  $("info-count").classList.toggle("none", !changed.length)
  zebra()
  if (!$("s-set").hidden) about(aboutNow && aboutNow.isConnected ? aboutNow : document.activeElement)
  if (typeof musicRender === "function") musicRender()
  driveRender()
  keepPointing()
  keys()
  cursor()
}
function zebra() {
  const p = panelAt(place), side = $("side-body").querySelector("[data-side]:not([hidden])")
  for (const box of [p, side, $("module-rows")]) if (box) [...box.querySelectorAll(".toggle-row, .field, .item, .wm-row")].filter(seen).forEach((r, i) => { const n = +r.parentNode.dataset.cols; r.classList.toggle("alt", (n ? Math.floor([...r.parentNode.children].indexOf(r) / n) : i) % 2 === 1) })
}
new MutationObserver(() => { zebra(); cursor() }).observe($("side"), { childList: true, subtree: true })
document.addEventListener("input", (e) => { if (e.target.type === "range") e.target.style.setProperty("--p", (e.target.value - e.target.min) / (e.target.max - e.target.min) * 100 + "%") })
function ztuneLogo() { const b = el("b", "xp-logo"), i = el("img"); i.src = "ztune_title.svg"; i.alt = "Z-Tune"; b.append(i); return b }
function xpList() {
  const list = $("xp-list"), now = experience().key
  if (!list.childElementCount) for (const [key, x] of Object.entries(XP)) {
    const b = el("button", "xp-row"), img = newArt(`x_${key}.jpg`, "", { cover: [.5, .5] }), text = el("div")
    text.append(key === "ztune" ? ztuneLogo() : el("b", "", x.name), key === "ztune" ? el("span", "badge-on", "Recommended") : "", el("p", "", x.about))
    b.append(img, text)
    b.dataset.xp = key
    b.dataset.help = `Change to ${x.name}`
    b.onclick = async () => {
      const was = experience()
      if (was.key === key && !changedKeys().length) return
      if (await confirmBox(`Change to ${x.name}?`, "The picture, the feel and the additions change to this experience's. Your save, your disc, your controls and your display stay as they are.", "Change")) chooseXp(key)
    }
    list.append(b)
  }
  for (const b of list.children) b.classList.toggle("now", b.dataset.xp === now)
}
$("gfx-reset").onclick = async () => { const x = experience(); if (await confirmBox(`Back to ${x.name}?`, "Everything this experience sets goes back to its own.", "Reset")) change(x.patch) }
$("launcherWindow").onchange = (e) => { change({ launcherWindow: e.target.value }); call("window.full", { on: e.target.value === "full" || (e.target.value === "auto" && !!state.bigPicture) }).catch(() => { }) }
$("setup-again").onclick = () => { discOnly = discGiven = false; go("start/disc") }

// ---- the bar

// (tools/launcher_icons.py draws the pictures)
const tileArt = (key) => `icons/${key === "home" ? "play" : key}.svg`
function bar() {
  $("bar").replaceChildren(...TILES.map(([key, name, help]) => {
    const b = el("button", "t"), p = el("div", "p")
    p.append(newArt(tileArt(key)))
    b.append(p, el("span", "", name))
    b.dataset.go = key
    b.dataset.help = help ? `${name}: ${help}` : ""
    b.classList.toggle("now", key === area(place))
    return b
  }))
  if (state) shellRender()
}

// ---- the start: the first questions, or the garage

// this version put everyone's settings back once (GameSettings.ResetOnce): said at every start until OK is pressed
async function resetNotice() {
  if (state.settings.launcherNotice !== "reset") return
  if (!known() || await askBox("Your settings have been reset", `Some graphics options weren't working properly and have been removed for now, so this version had to reset your settings. The picture, sound, camera and physics options are back to what ${experience().name} uses. Your saves, disc, controls, display and mods haven't changed. You can set the rest again in Options.`, "OK", { say: true })) change({ launcherNotice: "" })
}
async function begin() {
  bar()
  await refresh()
  if (!state) return
  const wanted = location.hash.slice(1)
  if (state.platform === "linux") call("pads.watch").catch(() => { })
  if (state.platform !== "mac") wheelInit()
  await garageLook()
  if (wanted) go(wanted, true); else if (needsStart()) { discOnly = known(); discGiven = state.checks.disc; go(state.checks.disc ? "start/prep" : "start/disc", true) } else go("home", true)
  if (known() && !state.settings.launcherSetup) change({ launcherSetup: true }) // (a save is there: not a new player, whichever card is played next)
  if (!using) use("board") // (the arrow is there from the start, until the mouse is moved)
  loadSounds()
  resetNotice()
  checkUpdates(true)
  if (!layoutStart()) garageMake()
}
