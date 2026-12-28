"use strict"
// Mods with switches and options: the game's own (module_features.js), each a group of the Mods page, and the options
// they share with the installed mods that have some (docs/MODS.md, "Switches and options").

// What the page shows and changes: { id, name, author, version, about, features, options, on, off (a Set of keys),
// normalOff (a Set too: the features that are off as shipped), values { option: text }, note(feature) → [line, bad] or null, change({ on?, off?, values? }) }
let modulePage = null

const moduleValue = (m, o) => {
  const v = m.values[o.key]
  if (o.choices) return Math.max(0, o.choices.includes(v) ? o.choices.indexOf(v) : o.normal)
  return v === undefined || !isFinite(+v) ? o.normal : Math.min(o.most, Math.max(o.least, +v))
}
const moduleWords = (o, v) => {
  if (o.choices) return moduleName(o.choices[v])
  const digits = String(o.step).includes(".") ? String(o.step).split(".")[1].length : 0
  const n = v.toFixed(digits)
  return o.unit === "x" ? "x" + n : o.unit === "%" ? n + "%" : o.unit ? n + " " + o.unit : n
}
const moduleName = (word) => word ? word[0].toUpperCase() + word.slice(1).replaceAll("_", " ") : ""
// (an option at its normal value is not kept, so that a later release's normal value is used)
function moduleSet(m, o, v) {
  const values = { ...m.values }
  if (v === o.normal) delete values[o.key]; else values[o.key] = o.choices ? o.choices[v] : String(+(+v).toFixed(4))
  m.change({ values })
}

// ---- the game's own mods

function builtIn(def) {
  const set = state.settings, id = def.id
  const said = ((state.moduleStatus || {})[id] || {}).notApplied || {}
  // (a feature that is off as shipped is kept in rygar_on when it is on; the others in rygar_off when they are off)
  const keys = (k) => (set[id + k] || "").split(",").filter(Boolean)
  const normalOff = new Set(def.features.filter((f) => f.normal === false).map((f) => f.key))
  return {
    ...def, tips: true, presets: { rules: { name: "Rules only", groups: ["Race weekend", "Rules", "Economy"] } }, on: set[id], normalOff,
    off: new Set([...keys("Off"), ...[...normalOff].filter((k) => !keys("On").includes(k))]), values: set[id + "Values"] || {},
    note: (f) => {
      if (said[f.key]) return ["Not applied the last time: " + said[f.key], true]
      if (f.key === "start_types" && set.startType === "rolling") return ["Every race rolls, in two files: the start type is set to rolling (Enhancements)", false]
      if (f.key === "start_types" && set.startType !== "original") return [`Overridden: the start type is set to ${set.startType} (Enhancements)`, false]
      if (f.key === "start_types" && !(set.vspec && set.useSpecIIImage)) return ["Super Wagon and Six Cylinder need Z-tune with a Spec II image", false]
      return null
    },
    change: (c) => change({
      ...(c.on === undefined ? {} : { [id]: c.on }), ...(c.off ? { [id + "Off"]: [...c.off].filter((k) => !normalOff.has(k)).join(","), [id + "On"]: [...normalOff].filter((k) => !c.off.has(k)).join(",") } : {}), ...(c.values ? { [id + "Values"]: c.values } : {}),
    }),
  }
}
// "Reset tips": the game shows its one-time tips again when this number is another one (src/hal/rygar/tips.cpp)
const TIPS = "tips_reset"
const tipsKept = (m) => m.values[TIPS] ? { [TIPS]: m.values[TIPS] } : {}
// ---- the installed mods with switches (Mods.cs, ModSwitches.cs), by their folder

const modOf = (name) => mods && mods.mods.find((m) => m.name === name)
function installedMod(name) {
  const m = modOf(name)
  if (!m || !m.switches) return null
  const s = m.switches, said = ((state.moduleStatus || {})["mod:" + name] || {}).notApplied || {}
  const choose = (what) => guarded(async () => { mods = await call("mods.choose", { name, ...what }); renderMods() })
  return {
    id: name, name: m.title, full: "As its author made it", on: m.on, stop: modsWait(),
    features: s.features.map((f) => ({ ...f, group: "", when: "start" })), options: s.options,
    off: new Set(s.features.filter((f) => !f.on).map((f) => f.key)), normalOff: new Set(s.features.filter((f) => !f.normal).map((f) => f.key)),
    values: Object.fromEntries(s.options.filter((o) => o.value !== o.choices[o.normal]).map((o) => [o.key, o.value])),
    note: (f) => said[f.key] ? ["Not all of it was used the last time: " + said[f.key], true] : null,
    change: (c) => c.on !== undefined ? modSwitch(m, c.on) : choose({
      ...(c.off ? { features: Object.fromEntries(s.features.map((f) => [f.key, !c.off.has(f.key)])) } : {}),
      ...(c.values ? { options: Object.fromEntries(s.options.map((o) => [o.key, c.values[o.key] ?? o.choices[o.normal]])) } : {}),
    }),
  }
}

function renderModules() {
  const m = builtIn(MODULES[0])
  $("rygar").classList.toggle("on", m.on)
  $("rygar").setAttribute("aria-checked", m.on)
  $("rygar-sub").textContent = `By ${m.author}, version ${m.version}. Your save works without it too.`
  moduleRefresh()
}

// ---- the options: on Rygar Edition's own page, or in a box over the list of installed mods

function moduleShow(source, where) {
  modulePage = source
  where.append($("module-body"))
  $("module-rows").replaceChildren()
  $("module-tips").textContent = "Reset tips"
  moduleRender()
  $("module-rows").scrollTop = 0
}
function moduleOpen(source) {
  moduleShow(source, $("module-modal").firstElementChild)
  openLayer($("module-modal"))
}
let rygarOpen = false
function rygarPage(on) {
  const was = rygarOpen
  rygarOpen = on
  if (on) moduleShow(() => builtIn(MODULES[0]), $("rygar-page")); else if (was) modulePage = null
}
$("rygar").onclick = () => change({ rygar: !state.settings.rygar })
const moduleRefresh = () => { if (modulePage) moduleRender() }
const moduleClosed = () => { modulePage = null }

const modulePresets = (m) => {
  const groups = m.presets || {}
  return [["full", m.full || "Full edition", [...(m.normalOff || [])]], ...Object.entries(groups).map(([key, p]) => [key, p.name, m.features.filter((f) => !p.groups.includes(f.group)).map((f) => f.key)]).filter(([, , off]) => off.length)]
}
function modulePreset(m) {
  if (Object.keys(m.values).some((k) => k !== TIPS)) return "custom"
  const off = m.features.map((f) => f.key).filter((k) => m.off.has(k))
  const p = modulePresets(m).find(([, , keys]) => keys.length === off.length && keys.every((k) => off.includes(k)))
  return p ? p[0] : "custom"
}

// The rows are made once and then only set, so that a slider being dragged stays the same element.
function moduleRows(m, box) {
  for (const group of [...new Set(m.features.map((f) => f.group))]) {
    const sec = el("div", "evo-group")
    const head = el("div", "evo-group-head")
    head.append(el("span", "", group || "Features"))
    const mine = m.features.filter((f) => f.group === group)
    if (mine.every((f) => f.when === "start")) head.append(el("em", "module-when", "from the next start"))
    sec.append(head)
    for (const f of mine) {
      const card = el("div", "module-feature")
      const row = el("div", "toggle-row")
      const text = el("div")
      text.append(el("div", "toggle-title", f.name), el("div", "toggle-sub", f.about))
      const note = el("div", "module-note")
      note.dataset.note = f.key
      text.append(note)
      const sw = el("button", "switch")
      sw.setAttribute("role", "switch")
      sw.setAttribute("aria-label", f.name)
      sw.dataset.feature = f.key
      sw.onclick = () => {
        const now = modulePage(), off = new Set(now.off)
        if (off.has(f.key)) off.delete(f.key); else off.add(f.key)
        now.change({ off })
      }
      row.append(text, sw)
      card.append(row)
      for (const o of m.options.filter((o) => o.feature === f.key)) {
        const field = el("label", "module-option" + (o.choices ? "" : " range-field"))
        field.dataset.tip = o.about
        const name = el("span", "", o.name)
        let input
        if (o.choices) {
          input = el("select")
          o.choices.forEach((c, i) => { const e = el("option", "", moduleName(c)); e.value = i; input.append(e) })
          input.onchange = () => moduleSet(modulePage(), o, +input.value)
        } else {
          input = el("input")
          input.type = "range"
          Object.assign(input, { min: o.least, max: o.most, step: o.step })
          input.oninput = () => moduleSet(modulePage(), o, +input.value)
          name.append(" ", el("b"))
        }
        input.dataset.option = o.key
        field.append(name, input)
        card.append(field)
      }
      sec.append(card)
    }
    box.append(sec)
  }
}
function moduleRender() {
  const m = modulePage(), box = $("module-rows")
  if (!m) return closeLayer($("module-modal"))
  if (!box.childElementCount) {
    moduleRows(m, box)
    $("module-preset").replaceChildren(...[...modulePresets(m), ["custom", "Custom"]].map(([key, name]) => { const e = el("option", "", name); e.value = key; return e }))
  }
  $("module-name").textContent = m.name
  $("module-on").classList.toggle("on", m.on)
  block($("module-on"), m.stop)
  $("module-on").setAttribute("aria-checked", m.on)
  const preset = modulePreset(m)
  $("module-preset").value = preset
  const off = !m.on && `${m.name} is off. Turn it on first.`
  block($("module-preset"), off)
  $("module-preset").querySelector("[value=custom]").hidden = preset !== "custom"
  $("module-tips").hidden = !m.tips
  block($("module-defaults"), off || preset === "full" && "Everything is as it comes already.")
  $("module-body").hidden = !m.on && rygarOpen // (a mod's features are there while it is on)
  $("module-off").hidden = m.on
  box.hidden = !m.on
  for (const f of m.features) {
    const on = m.on && !m.off.has(f.key)
    const sw = box.querySelector(`[data-feature="${f.key}"]`)
    sw.classList.toggle("on", on)
    sw.setAttribute("aria-checked", on)
    block(sw, off)
    const note = on && m.note ? m.note(f) : null, line = box.querySelector(`[data-note="${f.key}"]`)
    line.hidden = !note
    line.textContent = note ? note[0] : ""
    line.classList.toggle("bad", !!(note && note[1]))
    for (const o of m.options.filter((o) => o.feature === f.key)) {
      const input = box.querySelector(`[data-option="${o.key}"]`), v = moduleValue(m, o)
      block(input, off || !on && `This is part of ${f.name}. Turn ${f.name} on first.`)
      input.closest("label").classList.toggle("dim", !on)
      if (document.activeElement !== input || o.choices) input.value = v
      if (!o.choices) input.closest("label").querySelector("b").textContent = moduleWords(o, v)
    }
  }
}
$("module-on").onclick = () => { const m = modulePage(); m.change({ on: !m.on }) }
$("module-preset").onchange = (e) => {
  const m = modulePage(), p = modulePresets(m).find(([key]) => key === e.target.value)
  if (p) m.change({ off: new Set(p[2]), values: tipsKept(m) })
}
$("module-defaults").onclick = () => { const m = modulePage(); m.change({ off: new Set(m.normalOff || []), values: tipsKept(m) }) }
$("module-tips").onclick = () => {
  const m = modulePage()
  m.change({ values: { ...m.values, [TIPS]: String((+m.values[TIPS] || 0) + 1) } })
  $("module-tips").textContent = "Tips will show again"
}
$("module-close").onclick = () => closeLayer()
