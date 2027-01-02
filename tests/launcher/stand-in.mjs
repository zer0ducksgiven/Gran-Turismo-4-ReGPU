// What stands in for the launcher behind its page (Bridge.cs) in the page's tests: it keeps the settings it is given and
// answers as the launcher does. first: a player who has chosen nothing yet, with no disc and no save.
const settings = {
  profile: "enhanced", lookCamera: true, nativeLines: true, sharpTextures: false, rtReflections: false, rtCarShadows: false, msaa: 0, sceneLines: 1, resolution: "1920x1080", fullscreen: false, vsync: true, maxFps: 0, menuFps: 180, frameInterpolation: false, physicsHz: 360, aspect: "native", renderScale: 0,
  clarity: true, oldRenderer: false, legacySpecII: false, launcherMusic: 60, launcherSounds: 80, launcherWindow: "auto", launcherSetup: true, wantInteriors: true, wantCarPhotos: true, texturePacks: true, carDetail: "high", ultrawide: true, deflicker: false, tonemap: false, settingsReset: 1, launcherNotice: "",
  triggerEffects: true, controllerBackground: true, showroomRotate: true, stickDeadzoneLeft: -1, stickDeadzoneRight: -1,
  clearSound: true, sharpUi: true, uiUpscale: "off", uiFont: "", gt3Camera: false, chaseCamera: true, gridCars: 6, lapMultiplier: 1, startType: "original", aiDrivers: "auto", aiStrength: 100, skipMissionWait: false, coop: true, padLayout: "", padButtons: "", wheelButtons: "", drivingAids: "original", damageDriving: false, cockpitMirrors: "off",
  raceGauge: "original", wheel: "auto", wheelRotation: 900, wheelDeadzone: 0, wheelSteer: "x", wheelThrottle: "", wheelBrake: "", wheelClutch: "", ffbGain: 50, ffbSpring: 100, ffbDamper: 100, ffbConstant: 100, ffbInvert: false, vspec: true, evoOff: "", evoOn: "", rygar: false, rygarWarningSeen: false, rygarOff: "", rygarOn: "",
  rygarValues: {}, useSpecIIImage: false, specIISounds: true, specIIEventChanges: true, soundtrack: "usa", europeDisc: "", randomPrizes: false, randomTracks: false, randomSeed: "", tripleResolution: "same", tripleFullscreen: true, tripleMode: "auto", tripleFov: 0, tripleDiag: 27, tripleDist: 60, tripleBezelMm: 0,
  tripleGapMm: 0, tripleAngleLeft: 0, tripleAngleRight: 0, tripleCarSize: 100, telemetry: false, telemetryTarget: "127.0.0.1:5300", telemetryFormat: "fm7", discordStatus: true, vrMode: "stereo", vrResolution: "same", vrScreenWidth: 2.2, vrScreenDistance: 2.5, vrIpd: 0, vrEyeScale: 1,
  vrHudDistance: 1.5, vrHudSize: 50, disc: "/games/gt4.iso", memoryCard: "",
}
const KEYS = ["profile", "physicsHz", "menuFps", "frameInterpolation", "aspect", "renderScale", "nativeLines", "sceneLines", "clarity", "sharpTextures", "msaa", "texturePacks", "carDetail", "rtReflections", "rtCarShadows", "ultrawide", "deflicker", "tonemap", "sharpUi", "uiUpscale", "clearSound", "triggerEffects", "showroomRotate", "lookCamera", "gt3Camera", "chaseCamera"]
const enhanced = Object.fromEntries(KEYS.map((k) => [k, settings[k]]))
const old = { ...enhanced, physicsHz: 60, menuFps: 60, aspect: "4:3", carDetail: "original", sharpUi: false, ultrawide: false, texturePacks: false, clarity: false, deflicker: true, clearSound: false, triggerEffects: false, lookCamera: false, showroomRotate: false, chaseCamera: false }
const experiences = [
  { key: "original", patch: { ...old, profile: "original", nativeLines: false, renderScale: 1, vspec: false } }, { key: "original_hd", patch: { ...old, profile: "original_hd", vspec: false } },
  { key: "enhanced", patch: { ...enhanced, vspec: false } }, { key: "ztune", patch: { ...enhanced, vspec: true } },
]
const named = (...a) => a.map(([value, name]) => ({ value, name }))
const options = {
  experiences, profiles: [], resolutions: ["1280x720", "1920x1080", "2560x1440"], aspects: named(["native", "Fill the screen"], ["16:9", "16:9"], ["4:3", "4:3 (PS2)"]), fps: [0, 60, 120, 144, 165, 240], physicsHz: [60, 120, 180, 240, 360], menuFps: [60, 120, 180, 240], gridCars: [6, 12, 24], lapMultipliers: [1, 1.5, 2],
  aiDrivers: named(["auto", "Automatic"], ["modern", "Modern"], ["original", "Original"]), aiStrengths: [80, 90, 100, 110], startTypes: named(["original", "Original (by course)"], ["rolling", "Rolling"], ["standing", "Standing"]), drivingAids: named(["original", "Each car's own"], ["tcs", "TCS only"], ["off", "Off"]), padLayouts: named(["modern", "Modern"], ["forza", "Forza"], ["shoulder", "Bumpers"], ["original", "Original"]),
  raceGauges: [["original", "Original", "GT4's own"], ["arc", "Open arc", "Bent round the gear"], ["sweep", "Sweep", "A bar, no needle"], ["heritage", "Heritage", "A painted clock"], ["ring", "Gear ring", "A thin line"]].map(([value, name, about]) => ({ value, name, about })),
  renderScale: named([0, "Native"], [1, "1x (PS2)"], [2, "2x"], [3, "3x"]), carDetails: named(["original", "Original (PS2)"], ["high", "High"], ["ultra", "Ultra"]), uiUpscale: [{ value: "off", name: "Off", scale: 1 }], fonts: [], tripleFov: named([0, "Auto"]), tripleResolutions: [], vrModes: named(["stereo", "Stereo"], ["screen", "Virtual screen"]),
}
const cards = [{ name: "ztune", bytes: 8e6, lastSaved: "2026-12-20T08:55:00", active: true, gt4: true, saves: ["Gran Turismo 4"], specii: false, speciiActive: false, cheats: { money: false, licenses: false, arcade: false } }, { name: "port0", bytes: 0, lastSaved: null, active: false, gt4: false, saves: [], specii: false, speciiActive: false, cheats: { money: false, licenses: false, arcade: false } }]
const words = { garage: "Rygar's Garage", complete: "1.8 %", aspec: "145", bspec: "0", days: "28", cars: "5", car: "Honda CIVIC SiR-II (EG) '91", power: "261HP", weight: "915kg", money: "69,768", date: "29 APR", sale: "Toyota, Peugeot, Chevrolet" }

// The campaigns behind the Play page, and a small Campaign creator that speaks the helper's protocol: enough pages of
// each kind (list, form, rows with every control, a long list, a picker, a text, a question, a file, a test game).
function campaigns(test) {
  const list = [
    { id: "rookie_road", name: "Rookie Road", author: "Rygar", version: "1.2", description: "From a tired hatchback to the World Championship, with 5,200 Cr. to start.", playable: true, problem: "", slots: [{ name: "slot1", lastSaved: "2026-12-28T21:14:00", bytes: 4e5, saved: true }, { name: "slot2", lastSaved: "2026-12-12T09:02:00", bytes: 4e5, saved: true }] },
    { id: "needs_cars", name: "Group B Years", author: "Someone", version: "0.3", description: "Rally cars only.", playable: false, problem: "Enable rally_pack for this disc in Mods", slots: [] },
  ]
  return { campaigns: test.campaigns || list, last: test.last || "", running: test.running, disc: test.disc, error: test.listError || "" }
}

function creator(test) {
  const act = (label, value, run, more) => ({ kind: "action", label, value, hint: "", other: "", enabled: true, bad: false, go: true, run, ...more })
  const head = (label) => ({ kind: "heading", label })
  const info = (label, value, more) => ({ kind: "info", label, value, bad: false, ...more })
  const choice = (label, options, get, set, hint) => ({ kind: "choice", label, options, current: get, hint: hint || "", enabled: true, run: set })
  const title = (text) => ({ t: "title", text }), fact = (label, value) => ({ t: "fact", label, value })
  const data = { name: "My campaign", id: "my_campaign", start: 0, laps: 3, mileage: .12, ending: 1, cars: 0, bonus: 0, undo: 0, events: 40, course: "tsukuba", courseName: "Tsukuba Circuit", note: null }
  let stack = [{ page: "list", sel: 0 }], rev = 1, modal = {}, closed = false
  const top = () => stack.at(-1)
  const open = (page, more) => stack.push({ page, sel: 0, ...more })
  const saved = () => { data.note = { text: "Saved", bad: false } }
  const ask = (label, text, numeric, then) => { modal = { field: { label, text, numeric }, then } }
  const pages = {
    list: () => ({ title: "Campaign creator", rows: [act("New campaign", "", () => open("create")), head("Edit an installed campaign"), act("Rookie Road", "rookie_road", () => open("overview")), act("Group B Years", "Enable rally_pack for this disc in Mods", () => { data.note = { text: "Enable rally_pack for this disc in Mods", bad: true } }, { bad: true })] }),
    create: () => ({ title: "New campaign", submit: 4, rows: [head("GT Mode"), choice("Starting point", ["Current disc", "Empty campaign"], data.start, (v) => data.start = v), act("Name", data.name, () => ask("Campaign name", data.name, false, (v) => data.name = v), { go: false }), info("Required disc", "SCUS-97328"), act("Create and edit campaign", "", () => { stack = [stack[0], { page: "overview", sel: 1 }] }, { hint: "Open the campaign editor" })] }),
    overview: () => ({ title: "Edit campaign", rows: [head("GT Mode"), act("Events", "143 events", () => open("halls"), { hint: "Edit halls, races, opponents and prizes" }), act("Dealers", "118 stock lists", () => open("picker")), act("Progression", "Disc rules", () => open("progression")), head("Campaign"), info("Campaign ID", data.id), act("Undo last change", "", () => { data.undo++ }, { go: false }), act("Remove campaign", "", () => { modal = { question: { title: "Remove campaign?", lines: [data.name, "Its files go from the mod."], yes: "Remove", no: "Keep it" }, then: (yes) => { if (yes) data.note = { text: "Removed", bad: false } } } }, { go: false }), head("Test and export"), act("Check campaign", "Ready", () => {}), act("Test campaign", "Temporary save", () => { modal = { launch: { campaign: data.id, folder: "C:/temp/gt4-test" } } }), act("Export ZIP", data.id + ".zip", () => { modal = { file: { mode: "save", name: data.id + ".zip", filters: [["Campaign ZIP", "zip"]] } } }), act("Publish", "", () => {}, { enabled: false, go: false, hint: "Check the campaign first, then export it." })] }),
    halls: () => ({ title: "Events", parent: "Edit campaign", rows: [head("All races"), choice("Opponents", ["Event's own", "1", "3", "5", "7", "11", "15"], data.cars, (v) => data.cars = v), head("Halls"), act("Beginner Events", "40 events", () => open("hall", { hall: "Beginner Events" })), act("Professional Hall", "9 events", () => open("hall", { hall: "Professional Hall" })), act("Extreme Hall", "Empty", () => open("hall", { hall: "Extreme Hall" }))] }),
    hall: () => ({ title: top().hall, parent: "Events", rows: [head("Hall settings"), act("Create new event", "", () => {}), head("Event order"), ...Array.from({ length: data.events }, (_, i) => act(`${i + 1}. ${i ? "Club race " + (i + 1) : "Sunday Cup"}`, "5 races", () => open("event", { event: i ? "Club race " + (i + 1) : "Sunday Cup" })))] }),
    event: () => ({ title: top().event, parent: top().hall || "Beginner Events", rows: [head("Event settings"), act("Edit this event", "Cars, rules and races", () => {}), act("Prizes", data.bonus ? data.bonus + " cars in draw" : "Toyota Vitz F '99", () => {}, { other: "Add bonus car", hint: "Edit prize money and prize cars" }), { kind: "slider", label: "Mileage", value: Math.round(data.mileage * 100) + ",000 km", fraction: data.mileage, hint: "What the prize car has on the clock", enabled: true, run: (v) => data.mileage = v }, choice("Show ending", ["Off", "On"], data.ending, (v) => data.ending = v), head("Races"), act("Race 1", `${data.courseName}, ${data.laps} laps`, () => open("race"))] }),
    race: () => ({ title: "Race 1", parent: top().event || "Sunday Cup", rows: [act("Course", data.courseName, () => open("picker"), { hint: "Choose a track" }), act("Laps", String(data.laps), () => ask("Laps", String(data.laps), true, (v) => data.laps = +v), { go: false }), act("Opponent 1", "Honda CIVIC SiR-II", () => {})] }),
    picker: () => ({ title: "Choose a course", parent: "Race 1", rows: [act("Search", top().find || "All", () => ask("Search", top().find || "", false, (v) => top().find = v), { go: false, hint: "filter by name" }), ...[["tsukuba", "Tsukuba Circuit"], ["r_suzuka", "Suzuka Circuit Reverse"], ["motegi", "Twin Ring Motegi"], ["nowhere", "A course with no photo"]].filter(([, n]) => !top().find || n.toLowerCase().includes(top().find.toLowerCase())).map(([id, n]) => act(n, "", () => { data.course = id; data.courseName = n; stack.pop(); saved() }, { go: false, course: id }))] }),
    progression: () => ({ title: "Progression", parent: "Edit campaign", rows: [head("New game"), choice("Starting garage", ["Disc cars", "Empty"], 0, () => {}), choice("Show ending", ["Off", "On"], data.ending, (v) => data.ending = v)] }),
  }
  const details = (page, row) => {
    if (row && row.course) return [title(row.label), { t: "course", id: row.course, name: row.label }, fact("Length", "2.045 km")]
    if (top().page === "race") return [title("Race 1"), { t: "course", id: data.course, name: data.courseName }, fact("Laps", String(data.laps)), { t: "rule" }, { t: "car", id: "civic_sir2_92", name: "Honda CIVIC SiR-II (EG) '91", paint: 0, color: "#b01c24" }]
    const out = [title(row ? row.label : page.title), { t: "note", text: row && row.hint || "Every change is saved as it is made." }]
    if (row && row.label === "Events") out.push(fact("Events", "143"), fact("Races", "522"), { t: "rule" }, fact("Beginner Events", "8"), fact("Professional Events", "9"), fact("Extreme Events", "7"), fact("Endurance Events", "16"))
    if (row && row.bad) out.push({ t: "text", text: row.value, bad: true })
    return out
  }
  const view = () => {
    const page = pages[top().page](), rows = page.rows
    if (top().sel >= rows.length || !rows[top().sel].run) top().sel = Math.max(0, rows.findIndex((r) => r.run))
    const row = rows[top().sel]
    return { rev, page: top().page, key: `${top().page}|${page.title}|`, depth: stack.length, title: page.title, parent: page.parent || "", name: top().page === "list" || top().page === "create" ? "" : data.name, note: data.note,
      rows: rows.map(({ run, course, ...r }) => r), selected: top().sel, submit: page.submit ?? -1, hint: row && row.hint || "", details: details(page, row), field: modal.field || null, question: modal.question || null, file: modal.file || null, launch: modal.launch || null, closed }
  }
  return (a) => {
    (test.sent = test.sent || []).push(JSON.parse(JSON.stringify(a)))
    if (test.crFail) { const why = test.crFail; test.crFail = ""; throw new Error(why) }
    if (test.crDead) throw new Error("The campaign editor stopped. Try again.")
    const done = () => ({ view: view() })
    if (a.cmd === "view") { if (closed) { closed = false; stack = [{ page: "list", sel: 0 }]; rev++ } return done() }
    if (a.cmd === "back") { data.note = null; modal = {}; if (stack.length > 1) stack.pop(); else closed = true; rev++; return done() }
    if (a.cmd === "text" || a.cmd === "answer" || a.cmd === "file" || a.cmd === "launched") {
      const then = modal.then
      modal = {}; rev++; data.note = null
      if (a.cmd === "text" && a.value !== null && then) { then(a.value); saved() }
      if (a.cmd === "answer" && then) then(a.yes)
      if (a.cmd === "file" && a.path) data.note = { text: "Exported " + a.path, bad: false }
      if (a.cmd === "launched") data.note = a.error ? { text: a.error, bad: true } : { text: "The test game started.", bad: false }
      return done()
    }
    if (a.rev !== rev || modal.field || modal.question) return done()
    const page = pages[top().page](), row = page.rows[a.row]
    top().sel = a.row
    if (a.cmd === "focus") return { details: details(page, row), hint: row.hint || "" }
    data.note = null
    if (a.cmd === "press") row.run()
    else if (a.cmd === "other") { if (row.other) { data.bonus = data.bonus ? data.bonus + 1 : 2; saved() } }
    else if (a.cmd === "choose") { row.run(a.option); saved() }
    else if (a.cmd === "slide") { row.run(a.value); saved() }
    rev++
    return done()
  }
}

export const fake = (platform, { first = false } = {}) => `(() => {
  navigator.getGamepads = () => [] // (the PC's own controllers would press buttons in the tests)
  const settings = ${JSON.stringify(first ? { ...settings, disc: "", launcherSetup: false, vspec: false } : settings)}
  ${campaigns}
  ${creator}
  let campaignEditor = null
  window.test = { saves: 0, settings, status: null, mods: [], running: false, disc: ${!first}, save: ${!first}, calls: [], slow: {}, interiors: { installed: true, current: true, bytes: 419430400, busy: false }, photos: { installed: true, current: true, bytes: 209715200, busy: false }, update: { installed: "1.3.2", latest: "1.3.2", available: false } }
  const copy = (x) => JSON.parse(JSON.stringify(x))
  const told = () => ({ settings: copy(settings), shown: copy(settings), moduleStatus: test.status, platform: "${platform}", version: "1.3.2", paths: { root: "/games/gt4", game: "/games/gt4/app", settings: "/games/gt4/app/gt4.ini", memcard: "/games/gt4/app/memcard/ztune" }, runner: null, bigPicture: false,
    checks: { exe: true, disc: test.disc, discName: test.disc ? "gt4.iso" : "", save: test.save, card: "ztune", running: test.running, openxr: false, specii: false, europeDisc: !!settings.europeDisc, europeDiscName: settings.europeDisc.split("/").pop() }, options: ${JSON.stringify(options)} })
  const mods = () => ({ mods: copy(test.mods), loose: 0, running: test.running, disc: true })
  const answer = (cmd, a) => {
    test.calls.push(cmd)
    if (cmd === "wheel.watch") (test.watches = test.watches || []).push(copy(a))
    if (cmd === "save") { test.saves++; test.shown = a.shown; a = a.settings; Object.assign(settings, copy(a)); settings.rygarValues = a.rygarValues }
    if (cmd === "state" || cmd === "save") return told()
    if (cmd === "disc.find") return [{ path: "/games/Gran Turismo 4.iso", name: "Gran Turismo 4.iso", folder: "Games/PS2", bytes: 5314478080, good: true, note: "USA 1.01" }, { path: "/games/eu.iso", name: "Gran Turismo 4 (Europe).iso", folder: "Downloads", bytes: 5600000000, good: false, note: "European version" }]
    if (cmd === "disc.look") return { path: settings.disc, name: "gt4.iso", folder: "Games", bytes: 5314478080, good: !test.badDisc, note: test.badDisc ? "Not a disc image" : "USA 1.01" }
    if (cmd === "disc.use") { settings.disc = a.path; test.disc = true; return told() }
    if (cmd === "garage.state" || cmd === "garage.make") return { card: "ztune", save: test.save, lastSaved: test.save ? "2026-12-20T08:55:00" : null, picture: null, empty: null, words: test.save ? ${JSON.stringify(words)} : null, current: true, art: null, making: false }
    if (cmd === "sound.menu") return {}
    if (cmd === "music.list") return []
    if (cmd === "update.check") return test.update
    if (cmd === "update.apply") { test.update = { ...test.update, installed: test.update.latest, available: false }; return { files: 3, launcherChanged: false, update: test.update, state: told() } }
    const saves = () => ({ cards: copy([...${JSON.stringify(cards)}, ...(test.cards || [])]), backups: [], running: test.running, folder: "/games/gt4/app/memcard", speciiInstalled: false })
    if (cmd === "saves.list" || cmd === "saves.use" || cmd === "saves.useSpecII") return saves()
    if (cmd === "saves.import") { test.cards = [test.specCard]; return { name: test.specCard.name, state: saves() } }
    if (cmd === "saves.convertSpecII") {
      test.cards.push({ ...test.specCard, name: a.name + " Z-tune", gt4: true, specii: false })
      return { name: a.name + " Z-tune", state: saves(), needsDisc: true, needsZtune: false, summary: { carKey: 859, car: "Nissan SKYLINE GT-R V-spec II Nur (R34) '02", credits: 8874400, cars: 76, days: 161, licencesPassed: 85, racesWon: 212, lapRecords: 581, aSpecPoints: 71902, aSpecPointsZTune: 67388, usesZtune: true },
        notes: test.notes || [{ code: "colour", kind: "changed", text: "Paint numbers changed, so that cars keep their colour.", count: 0, items: [] }, { code: "stays-behind", kind: "lost", text: "Replays and ghosts stay on the Spec II card: Z-tune can't play them.", count: 1, items: [] },
          { code: "part-replaced", kind: "lost", text: "Parts Z-tune doesn't have: the stock ones are fitted instead.", count: 6, items: ["Mini Cooper 1.3i '98: turbo kit", "Mercedes-Benz SL 600 '04: gearbox", "Audi TT Coupe 3.2 quattro '03: tyres", "Ford Mustang GT '05: engine", "Toyota VSC: tyres", "Mazda RX-7: brakes"] }] }
    }
    if (cmd === "wheel.bindings") return { bindings: {}, names: {}, running: false }
    if (cmd === "wheel.saveBindings") { test.bindings = copy(a.bindings); return { running: false } }
    if (cmd === "report.preview") return { log: "gt4pc 1.3.2", system: { os: "Linux", gpu: "A graphics card", driver: "1.0" } }
    if (cmd === "europe.pick") { if (test.europe === "bad") throw new Error("This is the American disc."); if (test.europe) Object.assign(settings, { europeDisc: test.europe, soundtrack: "europe" }); return told() }
    if (cmd === "gt2.state") return { installed: false, incomplete: false, disc: "" }
    if (cmd === "interiors.state") return copy(test.interiors)
    if (cmd === "interiors.get") return new Promise((done) => { test.gotInteriors = (ok) => { if (ok) Object.assign(test.interiors, { installed: true, current: true }); done({ done: ok, state: copy(test.interiors) }) } })
    if (cmd === "interiors.stop") { test.gotInteriors(false); return null }
    if (cmd === "interiors.remove") { Object.assign(test.interiors, { installed: false, current: false }); return copy(test.interiors) }
    if (cmd === "photos.state") return copy(test.photos)
    if (cmd === "photos.get") return new Promise((done) => { test.gotPhotos = (ok) => { if (ok) Object.assign(test.photos, { installed: true, current: true }); done({ done: ok, state: copy(test.photos) }) } })
    if (cmd === "photos.stop") { test.gotPhotos(false); return null }
    if (cmd === "photos.remove") { Object.assign(test.photos, { installed: false, current: false }); return copy(test.photos) }
    if (cmd === "specii.state") return { disc: null, discName: "", game: "none", running: false }
    if (cmd === "campaign.list" || cmd === "campaign.play" || cmd === "campaign.deleteSave") {
      if (cmd === "campaign.play") (test.played = test.played || []).push(copy(a))
      if (cmd === "campaign.play") test.last = a.id ? a.id + "/" + (a.slot || "slot3") : ""
      if (cmd === "campaign.deleteSave") { const list = test.campaigns || campaigns(test).campaigns; const c = list.find((c) => c.id === a.id); c.slots = c.slots.filter((s) => s.name !== a.slot); test.campaigns = list }
      return campaigns(test)
    }
    if (cmd === "campaign.editor") {
      const reply = (campaignEditor = campaignEditor || creator(test))(a)
      return test.crDelay ? new Promise((done) => setTimeout(() => done(reply), test.crDelay)) : reply
    }
    if (cmd === "campaign.pickFile") { test.picked = copy(a); return "C:/out/" + a.name }
    if (cmd === "campaign.test") { test.tested = copy(a); if (test.testFails) throw new Error(test.testFails); return null }
    if (cmd === "mods.state") return mods()
    if (cmd === "mods.choose") {
      const s = test.mods.find((m) => m.name === a.name).switches
      for (const f of s.features) if (a.features && f.key in a.features) f.on = a.features[f.key]
      for (const o of s.options) if (a.options && o.key in a.options) o.value = a.options[o.key]
      return mods()
    }
    if (cmd === "mods.set") { test.mods.find((m) => m.name === a.name).on = a.on; return mods() }
    return {}
  }
  window.external = { receiveMessage: (f) => { test.in = f }, sendMessage: (text) => { const m = JSON.parse(text); if (m.frame === undefined) setTimeout(async () => {
    try { test.in(JSON.stringify({ id: m.id, ok: true, result: await answer(m.cmd, m.args) })) } catch (e) { test.in(JSON.stringify({ id: m.id, ok: false, error: e.message })) }
  }) } }
  window.tell = (event, data) => test.in(JSON.stringify({ event, data }))
})()`
