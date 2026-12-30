"use strict"
// Campaigns: the list of installed ones to play, and the Campaign creator. The creator is GT4 Revisited's: its screens
// run in the game's helper (campaign.editor), which sends a VIEW of the page it is on; this draws it and sends back what
// the player did. It keeps no campaign rules of its own.

const onCreator = () => place === "campaigns/creator"
const sentence = (t, otherwise) => { t = (t || "").trim(); if (!t) return otherwise; t = t[0].toUpperCase() + t.slice(1); return /[.!?]$/.test(t) ? t : t + "." }
const money = (n) => typeof n === "number" ? n.toLocaleString("en-US") + " Cr." : n || ""

// ---- the list

const cm = { turn: 0, data: null, sel: null, busy: false }

async function campaignsEnter() {
  const turn = ++cm.turn
  if (!cm.data) campaignsDraw("loading")
  try {
    const data = await call("campaign.list", {})
    if (turn !== cm.turn) return
    cm.data = data && data.campaigns ? data : { campaigns: [], error: (data && data.error) || "" }
  } catch (e) {
    if (turn !== cm.turn) return
    cm.data = { campaigns: [], error: e.message }
  }
  if (place === "campaigns") campaignsDraw()
}
// the disc's own GT Mode is in the list too: choosing it is how one gets back from a campaign to the usual career
const RETAIL = { id: "", name: "Original GT Mode", description: "Gran Turismo 4's own career, with the saves on your memory cards." }
const entries = () => !cm.data ? [] : cm.data.campaigns.length || cm.data.last ? [RETAIL, ...cm.data.campaigns] : []
const savesOf = (c) => (c.saves || c.slots || []).map((s) => { const slot = s.slot || s.name; return { slot, name: s.slot && s.name ? s.name : `Saved game ${String(slot).replace(/^slot/, "")}`, when: s.when || s.lastSaved, credits: s.credits } })
// the campaign that Play on the first page starts: "id/slot" (nothing: GT4's own)
const lastPlayed = () => String((cm.data && cm.data.last) || "").split("/")
const chosenCampaign = () => entries().find((c) => c.id === cm.sel) || entries().find((c) => c.id === lastPlayed()[0]) || entries()[0]

function campaignsDraw(how) {
  const box = $("cm-rows"), was = document.activeElement
  const had = was.closest("#cm-rows, #cm-side, #cm-foot") && (was.dataset.k || "")
  const rows = []
  if (how === "loading") rows.push(el("p", "cr-state", "Reading your campaigns…"))
  else {
    if (cm.data.error) {
      const again = el("button", "pill", "Try again")
      again.dataset.k = "again"; again.dataset.help = "Try again: Read the campaigns once more"
      again.onclick = () => { cm.data = null; campaignsEnter() }
      const bt = el("div", "bt")
      bt.append(again)
      rows.push(el("p", "cr-state error", sentence(cm.data.error)), bt)
    } else if (!cm.data.campaigns.length) rows.push(el("p", "cr-state", "No campaigns yet. Make one with the Campaign creator, or install one on the Mods page."))
    const chosen = chosenCampaign()
    cm.sel = chosen ? chosen.id : null
    entries().forEach((c, i) => {
      const b = el("button", "cr-row cm-row" + (i % 2 ? " odd" : "") + (c.id === cm.sel ? " on" : "")), text = el("span", "n", c.name || c.id)
      const sub = c === RETAIL ? "The game as it is on your disc" : [c.author && `by ${c.author}`, c.version && `version ${c.version}`].filter(Boolean).join(" · ")
      if (sub) text.append(el("small", "", sub))
      const problem = c.problem || c.error, count = savesOf(c).length
      b.append(text, el("span", "v" + (problem || c.playable === false ? " bad" : ""), problem || (count ? `${count} save${count > 1 ? "s" : ""}` : "")))
      if (c.id === lastPlayed()[0]) b.append(el("span", "badge-on", "Play starts this"))
      b.dataset.k = "c:" + c.id; b.dataset.id = c.id
      b.dataset.help = `${c.name || c.id}: Play it`
      b.onclick = () => { campaignChoose(c.id); const first = $("cm-side").querySelector("button"); if (first) focusOn(first, true) }
      rows.push(b)
    })
  }
  box.replaceChildren(...rows)
  campaignDetails()
  shellRender()
  if (layer() || place !== "campaigns") return
  const all = [...document.querySelectorAll("#cm-rows button, #cm-side button, #cm-foot button")]
  const again = had && all.find((x) => x.dataset.k === had)
  if (again) focusOn(again, true)
  else if (how !== "loading") focusOn(box.querySelector(".cm-row.on") || box.querySelector("button") || $("cm-creator"), true)
}

function campaignChoose(id) {
  if (cm.sel === id) return
  cm.sel = id
  for (const b of $("cm-rows").querySelectorAll(".cm-row")) b.classList.toggle("on", b.dataset.id === id)
  campaignDetails()
}

// the chosen campaign at the right: what it is, and the ways to play it
function campaignDetails() {
  const box = $("cm-side"), c = chosenCampaign()
  if (place === "campaigns") $("side-title").textContent = c ? c.name || c.id : "Campaigns"
  if (!c) { box.replaceChildren(el("p", "d-note", "A campaign is a GT Mode career of its own, with its own events, prizes and saves. Your normal saves are never touched.")); return }
  const out = []
  if (c.description) out.push(el("p", "d-text", c.description))
  for (const [k, v] of [["Author", c.author], ["Version", c.version]]) if (v) out.push(fact(k, v))
  const problem = c.problem || c.error
  if (problem) out.push(el("p", "d-text bad", sentence(problem)))
  const why = c.playable === false && sentence(problem, "This campaign cannot be played with this disc.")
  const button = (cls, text, k, help, click) => {
    const b = el("button", cls, text)
    b.dataset.k = k; b.dataset.help = help; b.onclick = click
    return b
  }
  const bar = el("div", "d-buttons")
  if (c === RETAIL) {
    bar.append(button("primary", "Play", "new:", "Play: Start GT4's own GT Mode, and let Play start it from now on", () => campaignPlay(null, null)))
    box.replaceChildren(...out, bar)
    return
  }
  const fresh = button("primary", "New game", `new:${c.id}`, "New game: Start this campaign from the beginning, in a save of its own", () => campaignPlay(c.id, null))
  block(fresh, why)
  bar.append(fresh)
  if (!c.missing) out.push(el("p", "d-note", "Campaigns are not applied in the game yet: it starts GT4's own GT Mode, with this campaign's saves."), bar) // (not installed: its saves are kept, and can be deleted)
  out.push(el("h4", "d-head", "Saved games"))
  const saves = savesOf(c)
  if (!saves.length) out.push(el("p", "d-note", "None yet."))
  for (const s of saves) {
    const line = el("div", "cm-save"), text = el("div", "what", s.name)
    const last = lastPlayed()[0] === c.id && lastPlayed()[1] === s.slot
    text.append(el("small", "", [s.when && String(s.when).replace("T", " ").slice(0, 16), money(s.credits), last && "played last"].filter(Boolean).join(" · ")))
    const go = button("primary small", "Continue", `go:${c.id}:${s.slot}`, "Continue: Play on from this save", () => campaignPlay(c.id, s.slot))
    block(go, why)
    const del = button("ghost small danger", "Delete", `del:${c.id}:${s.slot}`, "Delete: Remove this saved game", () => campaignDelete(c, s))
    line.append(text, go, del)
    out.push(line)
  }
  box.replaceChildren(...out)
}

// play and delete answer with the list as it is then
function campaignsTake(data) {
  if (!data || !data.campaigns) return false
  cm.turn++
  cm.data = data
  if (place === "campaigns") campaignsDraw()
  return true
}
async function campaignPlay(id, slot) {
  if (cm.busy) return
  cm.busy = true
  toast("Starting the game.", true)
  await guarded(async () => { campaignsTake(await call("campaign.play", { id, slot })) })
  cm.busy = false
}
async function campaignDelete(c, s) {
  if (!await confirmBox("Delete this save?", `${s.name} of ${c.name || c.id} is removed for good. The campaign and your other saves stay.`, "Delete")) return
  await guarded(async () => { if (!campaignsTake(await call("campaign.deleteSave", { id: c.id, slot: s.slot }))) await campaignsEnter() })
}

// ---- the creator

// One opening of the creator: its own queue, so that a late answer of an earlier one touches nothing.
let cr = null

function creatorEnter() {
  cr = { queue: [], running: false, view: null, failed: "", sel: -1, helperSel: -1, asked: "", scroll: {} }
  creatorState("loading")
  creatorSend({ cmd: "view" })
}

// the box in the middle while there is no page to show
function creatorState(how, text) {
  $("title").textContent = "Campaign creator"
  $("head-camp").textContent = ""
  $("cr-note").textContent = ""
  $("cr-note").className = "cr-note"
  $("cr-submit").hidden = true
  $("cr-details").replaceChildren()
  $("side-title").textContent = ""
  const out = [el("p", "cr-state" + (how === "error" ? " error" : ""), how === "error" ? sentence(text, "The Campaign creator stopped.") : "Reading your disc…")]
  let again = null
  if (how === "error") {
    again = el("button", "pill", "Try again")
    again.id = "cr-again"; again.dataset.help = "Try again: Start the Campaign creator once more"
    again.onclick = creatorEnter
    const bt = el("div", "bt")
    bt.append(again)
    out.push(bt)
  }
  $("cr-rows").replaceChildren(...out)
  delete $("cr-rows").dataset.shape
  shellRender()
  if (again && !layer()) focusOn(again, true)
}

// Commands go one at a time, in order. A command about a row is checked as it is sent: it goes with the current rev
// only when that row is still the one the player saw, so that a press made twice can't land on another page.
function creatorSend(item) {
  const s = cr
  if (!s) return
  if (item.cmd === "focus") s.queue = s.queue.filter((q) => q.cmd !== "focus")
  if (item.cmd === "slide") s.queue = s.queue.filter((q) => !(q.cmd === "slide" && q.row === item.row))
  s.queue.push(item)
  pump(s)
}
function about_(row) { // what a command remembers of its row
  const r = cr.view.rows[row]
  return { row, key: cr.view.key, label: r.label, kind: r.kind, value: r.value }
}
async function pump(s) {
  if (s.running) return
  s.running = true
  while (s === cr && s.queue.length) {
    const item = s.queue.shift(), v = s.view
    let args = { cmd: item.cmd, ...item.args }
    if (item.row !== undefined) {
      const r = v && v.rows[item.row]
      if (!r || v.field || v.question || v.file || v.launch || v.key !== item.was.key || r.label !== item.was.label || r.kind !== item.was.kind) continue
      if ((item.cmd === "press" || item.cmd === "other") && r.value !== item.was.value) continue
      args = { ...args, rev: v.rev, row: item.row }
      if (item.cmd === "focus") s.helperSel = item.row
    } else if (item.cmd === "back" && v && (v.field || v.question || v.file || v.launch)) continue
    const busy = setTimeout(() => { if (s === cr && s.view) $("cr-note").textContent = "Working…" }, 500)
    let reply = null, broke = null
    try { reply = await call("campaign.editor", args) } catch (e) { broke = e.message }
    clearTimeout(busy)
    if (s !== cr || !onCreator()) break
    if (broke === null && reply && reply.ok === false) broke = reply.error || ""
    if (broke !== null || !reply) {
      // a command that was refused leaves the page as it is: ask for it again, and only give up if that fails too
      if (item.cmd === "focus" && s.view) continue // (only the panel is behind)
      s.queue = []
      if (s.view && item.cmd !== "view") { s.failed = broke; s.asked = ""; s.queue.push({ cmd: "view" }); continue }
      s.view = null
      creatorState("error", broke)
      break
    }
    if (reply.restarted) { s.failed = "The Campaign creator started again."; s.asked = ""; s.queue = [] }
    if (reply.view) creatorShow(reply.view)
    else if (reply.details && s.view && item.row === s.sel) {
      s.view.details = reply.details
      creatorDetails(reply.details)
      note(s.view.note && s.view.note.text, s.view.note && s.view.note.bad)
    } else note(s.view && s.view.note && s.view.note.text, s.view && s.view.note && s.view.note.bad)
  }
  s.running = false
}
function note(text, bad) {
  $("cr-note").textContent = text || ""
  $("cr-note").className = "cr-note" + (bad ? " bad" : "")
}

function creatorBack() {
  const s = cr
  // nothing to walk back through: still reading, or it failed
  if (!s || !s.view) { cr = null; return go("campaigns", true) }
  if (s.view.field || s.view.question || s.view.file || s.view.launch) return
  creatorSend({ cmd: "back" })
}

// ---- drawing a view

function creatorShow(view) {
  const s = cr, before = s.view
  if (view.closed) { cr = null; return go("campaigns", true) }
  const same = before && before.key === view.key
  if (before && !same) s.scroll[before.key] = $("panels").scrollTop
  const shape = JSON.stringify([view.key, view.submit, view.rows.map((r) => [r.kind, r.label, !!r.other, r.kind === "choice" && isSwitch(r)])])
  const active = document.activeElement, mine = !!active.closest("#cr-rows, #cr-foot") || active === document.body
  s.view = view

  // the title bar
  $("title").replaceChildren()
  if (view.parent) $("title").append(el("span", "par", view.parent), el("span", "sl", " / "))
  $("title").append(view.title || "Campaign creator")
  $("head-camp").textContent = view.name || ""

  const rows = $("cr-rows")
  if (rows.dataset.shape !== shape) {
    rows.dataset.shape = shape
    let n = 0
    rows.replaceChildren(...view.rows.map((r, i) => i === view.submit ? null : creatorRow(r, i, r.kind === "heading" ? (n = 0) : n++)).filter(Boolean))
  }
  view.rows.forEach((r, i) => { const e = rows.querySelector(`[data-row="${i}"]:not(.cr-more)`); if (e) creatorFill(e, r) })
  const pin = view.rows[view.submit], submit = $("cr-submit")
  submit.hidden = !pin
  if (pin) {
    submit.textContent = pin.label
    submit.dataset.row = view.submit
    creatorFill(submit, pin)
  } else delete submit.dataset.row

  note(view.note && view.note.text, view.note && view.note.bad)
  if (s.failed) { note(s.failed, true); s.failed = "" }
  creatorDetails(view.details)

  // Where the pointer goes: the row the player is on stays theirs, unless the page changed or the creator moved it
  let want = s.sel
  if (!same || view.selected !== s.helperSel || want >= view.rows.length) want = view.selected
  else if (before.rows[want] && view.rows[want].label !== before.rows[want].label) {
    const found = view.rows.findIndex((r) => r.label === before.rows[want].label)
    want = found < 0 ? view.selected : found
  }
  s.helperSel = view.selected
  s.sel = want
  if (!same) $("panels").scrollTop = s.scroll[view.key] || 0
  shellRender()
  const at = creatorAt(want) || creatorAt(view.rows.findIndex((r) => focusable(r)))
  if (at && mine && !layer() && !(same && active.isConnected && active !== document.body && +active.dataset.row === want)) focusOn(at, true)
  about(document.activeElement)
  keys(); cursor()
  creatorAsk(view)
}
const focusable = (r) => r.kind === "action" || r.kind === "choice" || r.kind === "slider"
const creatorAt = (i) => document.querySelector(`#cr-rows [data-row="${i}"]:is(button, input):not(.cr-more), #cr-rows [data-row="${i}"] input, #cr-submit[data-row="${i}"]`)
const isSwitch = (r) => r.options && r.options.length === 2 && r.options[0] === "Off" && r.options[1] === "On"

function creatorRow(r, i, n) {
  const odd = n % 2 ? " odd" : ""
  let e
  if (r.kind === "heading") return el("div", "cr-head", r.label)
  if (r.kind === "info") {
    e = el("div", "cr-row info" + odd)
    e.append(el("span", "n", r.label), el("span", "v"))
  } else if (r.kind === "slider") {
    e = el("div", "cr-row slider field range-field" + odd)
    const name = el("span", "", r.label + " "), input = el("input")
    name.append(el("b"))
    input.type = "range"; input.min = 0; input.max = 100; input.step = 1
    input.dataset.row = i
    e.append(name, input)
  } else {
    e = el("button", "cr-row " + r.kind + odd)
    e.append(el("span", "n", r.label))
    if (r.kind === "choice" && isSwitch(r)) e.append(el("span", "switch"))
    else e.append(el("span", "v"), el("span", r.kind === "choice" ? "down" : "go"))
  }
  e.dataset.row = i
  if (!r.other) return e
  const line = el("div", "cr-line" + odd), more = el("button", "cr-more", "…")
  more.dataset.row = i
  more.setAttribute("aria-label", r.other)
  more.dataset.help = `${r.label}: ${r.other}`
  line.append(e, more)
  return line
}
function creatorFill(e, r) {
  if (r.kind === "heading") return
  const v = e.querySelector(".v"), sw = e.querySelector(".switch"), input = e.querySelector("input")
  if (v) {
    v.textContent = r.kind === "choice" ? r.options[r.current] ?? "" : r.value || ""
    v.classList.toggle("bad", !!r.bad)
  }
  if (sw) sw.classList.toggle("on", r.current === 1)
  if (e.querySelector(".go")) e.querySelector(".go").hidden = !r.go
  if (input) {
    e.querySelector("b").textContent = r.value || ""
    if (editing() !== input) input.value = Math.round((r.fraction || 0) * 100)
    input.style.setProperty("--p", input.value + "%")
    input.dataset.help = r.hint ? `${r.label}: ${r.hint}` : r.label
    block(input, r.enabled === false && sentence(r.hint, "This cannot be changed now."))
  }
  if (r.kind === "info") return
  e.dataset.help = r.hint ? `${r.label}: ${r.hint}` : r.label
  if (e.tagName === "BUTTON") {
    e.setAttribute("aria-label", r.label)
    block(e, r.enabled === false && sentence(r.hint, "This cannot be changed now."))
  }
}

function creatorDetails(details) {
  let title = null
  const out = []
  for (const d of details || []) {
    if (d.t === "title" && title === null) title = d.text
    else if (d.t === "title") out.push(el("h3", "d-title", d.text))
    else if (d.t === "heading") out.push(el("h4", "d-head", d.text))
    else if (d.t === "note") out.push(el("p", "d-note", d.text))
    else if (d.t === "text") out.push(el("p", "d-text" + (d.bad ? " bad" : ""), d.text))
    else if (d.t === "fact") out.push(fact(d.label, d.value))
    else if (d.t === "rule") out.push(el("hr"))
    else if (d.t === "course") out.push(course(d))
    else if (d.t === "car") {
      const line = el("div", "d-car"), paint = el("i")
      if (/^#[0-9a-f]{3,8}$/i.test(d.color || "")) paint.style.background = d.color; else paint.hidden = true
      line.append(paint, el("span", "", d.name || d.id))
      out.push(line)
    } else if (d.t === "picture" && /^data:image\//.test(d.src || "")) {
      const img = el("img", "d-pic")
      img.src = d.src; img.alt = ""
      out.push(img)
    }
  }
  $("side-title").textContent = title || ""
  $("cr-details").replaceChildren(...out)
}
function fact(label, value) {
  const d = el("div", "d-fact")
  d.append(el("span", "", label), el("b", "", value))
  return d
}
// our own photo of the course, if the launcher has it; a reversed or 24 hour course is shown by its plain one
function course(d) {
  const box = el("figure", "d-course"), id = String(d.id || "")
  if (/^[a-z0-9_]+$/i.test(id)) {
    const plain = id.replace(/^r_/, ""), names = [...new Set([plain, plain.replace(/24$/, "")])], img = el("img")
    img.alt = ""
    img.onerror = () => { const next = names.shift(); if (next) img.src = `courses/${next}.png`; else img.remove() }
    img.onerror()
    box.append(img)
  }
  box.append(el("figcaption", "", d.name || id))
  return box
}

// ---- what a view asks for: text, a yes or no, a file, a test game

function creatorAsk(view) {
  const s = cr, what = view.question ? "question" : view.field ? "field" : view.file ? "file" : view.launch ? "launch" : ""
  if (!what) { s.asked = ""; return }
  const mark = view.rev + what
  if (s.asked === mark) return
  s.asked = mark
  const answer = (cmd, args) => { if (s === cr) creatorSend({ cmd, args }) }
  if (what === "question") {
    const q = view.question
    askBox(q.title, (q.lines || []).join("\n"), q.yes).then((v) => { $("confirm").querySelector("[data-choice=no]").textContent = "Cancel"; answer("answer", { yes: v !== null }) })
    const no = $("confirm").querySelector("[data-choice=no]")
    no.textContent = q.no || "Cancel"
    focusOn(no, true) // (the safe one is where the pointer starts)
  } else if (what === "field") {
    const f = view.field, input = $("confirm-input")
    input.maxLength = 200
    input.inputMode = f.numeric ? "numeric" : "text"
    input.oninput = f.numeric ? () => { const clean = input.value.replace(/\D/g, ""); if (clean !== input.value) input.value = clean } : null
    askBox(f.label, "", "Done", { input: f.text || "" }).then((v) => {
      input.maxLength = 32; input.inputMode = "text"; input.oninput = null
      answer("text", { value: v })
    })
  } else if (what === "file") {
    const f = view.file
    call("campaign.pickFile", { mode: f.mode, name: f.name, filters: f.filters })
      .then((path) => answer("file", { path: (path && path.path) || (typeof path === "string" && path) || null }))
      .catch((e) => { toast(e.message); answer("file", { path: null }) })
  } else {
    note("Starting the test game…")
    call("campaign.test", { campaign: view.launch.campaign, folder: view.launch.folder })
      .then(() => answer("launched", { error: null }))
      .catch((e) => answer("launched", { error: e.message }))
  }
}

// ---- what the player does

function creatorAct(i, cmd) {
  const s = cr, v = s && s.view, r = v && v.rows[i]
  if (!r || v.field || v.question || v.file || v.launch) return
  const was = about_(i)
  if (cmd) return creatorSend({ cmd, row: i, was })
  if (r.kind === "action") creatorSend({ cmd: "press", row: i, was })
  else if (r.kind === "choice") {
    const choose = (option) => creatorSend({ cmd: "choose", row: i, was, args: { option: +option } })
    if (isSwitch(r)) choose(r.current === 1 ? 0 : 1)
    else pickList(r.label, r.options.map((name, value) => ({ value, name })), r.current, choose)
  }
}
// the Square button, X on the keyboard: the row's "..." action
function creatorOther() {
  if (!onCreator() || layer() || editing()) return
  const e = document.activeElement.closest("[data-row]"), r = e && cr && cr.view && cr.view.rows[+e.dataset.row]
  if (r && r.other) creatorAct(+e.dataset.row, "other"); else blip("disable")
}
function creatorOtherHint() {
  const e = onCreator() && document.activeElement.closest("#cr-rows [data-row]"), r = e && cr && cr.view && cr.view.rows[+e.dataset.row]
  return r ? r.other || "" : ""
}
function creatorPoint(e) { // the panel at the right follows the row pointed at
  const t = e.closest && e.closest("#cr-rows [data-row], #cr-submit[data-row]")
  if (!t || !cr || !cr.view || layer()) return
  const i = +t.dataset.row
  if (i === cr.sel || cr.view.rows[i].kind === "info") return
  cr.sel = i
  creatorSend({ cmd: "focus", row: i, was: about_(i) })
}

// the launcher says when the test game has closed (Bridge.cs)
events.campaign = (d) => { if (d && d.test === "ended" && onCreator()) note("The test game has closed.") }

for (const id of ["cr-rows", "cr-foot"]) $(id).addEventListener("click", (e) => {
  const t = e.target.closest("button[data-row]")
  if (t) creatorAct(+t.dataset.row, t.classList.contains("cr-more") ? "other" : "")
})
$("cr-rows").addEventListener("input", (e) => {
  const i = +e.target.dataset.row
  if (cr && cr.view && cr.view.rows[i]) creatorSend({ cmd: "slide", row: i, was: about_(i), args: { value: e.target.value / 100 } })
})
document.addEventListener("focusin", (e) => {
  creatorPoint(e.target)
  const row = e.target.closest && e.target.closest("#cm-rows .cm-row")
  if (row) campaignChoose(row.dataset.id)
})
document.addEventListener("mouseover", (e) => { if (using === "mouse" && onCreator()) creatorPoint(e.target) })
$("cm-creator").onclick = () => go("campaigns/creator")
