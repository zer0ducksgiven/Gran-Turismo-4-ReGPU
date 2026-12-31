// What stands in for the launcher behind its page (Bridge.cs) in the page's tests: it keeps the settings it is given and
// answers as the launcher does. first: a player who has chosen nothing yet, with no disc and no save.
const settings = {
  profile: "enhanced", lookCamera: true, nativeLines: true, sharpTextures: false, msaa: 0, sceneLines: 1, resolution: "1920x1080", fullscreen: false, vsync: true, maxFps: 0, menuFps: 180, frameInterpolation: false, physicsHz: 360, aspect: "native", renderScale: 0,
  clarity: true, oldRenderer: false, legacySpecII: false, launcherMusic: 60, launcherSounds: 80, launcherWindow: "auto", launcherSetup: true, wantInteriors: true, texturePacks: true, carDetail: "high", ultrawide: true, deflicker: false, tonemap: false, settingsReset: 1, launcherNotice: "",
  triggerEffects: true, controllerBackground: true, showroomRotate: true, stickDeadzoneLeft: -1, stickDeadzoneRight: -1,
  clearSound: true, sharpUi: true, uiUpscale: "off", uiFont: "", gt3Camera: false, chaseCamera: true, gridCars: 6, lapMultiplier: 1, startType: "original", aiDrivers: "auto", aiStrength: 100, skipMissionWait: false, coop: true, padLayout: "", padButtons: "", wheelButtons: "", drivingAids: "original", damageDriving: false, cockpitMirrors: "off",
  raceGauge: "original", wheel: "auto", wheelRotation: 900, wheelDeadzone: 0, wheelSteer: "x", wheelThrottle: "", wheelBrake: "", wheelClutch: "", ffbGain: 50, ffbSpring: 100, ffbDamper: 100, ffbConstant: 100, ffbInvert: false, vspec: true, evoOff: "", evoOn: "", rygar: false, rygarOff: "", rygarOn: "",
  rygarValues: {}, useSpecIIImage: false, specIISounds: true, specIIEventChanges: true, randomPrizes: false, randomTracks: false, randomSeed: "", tripleResolution: "same", tripleFullscreen: true, tripleMode: "auto", tripleFov: 0, tripleDiag: 27, tripleDist: 60, tripleBezelMm: 0,
  tripleGapMm: 0, tripleAngleLeft: 0, tripleAngleRight: 0, tripleCarSize: 100, telemetry: false, telemetryTarget: "127.0.0.1:5300", telemetryFormat: "fm7", discordStatus: true, vrMode: "stereo", vrResolution: "same", vrScreenWidth: 2.2, vrScreenDistance: 2.5, vrIpd: 0, vrEyeScale: 1,
  vrHudDistance: 1.5, vrHudSize: 50, disc: "/games/gt4.iso", memoryCard: "",
}
const KEYS = ["profile", "physicsHz", "menuFps", "frameInterpolation", "aspect", "renderScale", "nativeLines", "sceneLines", "clarity", "sharpTextures", "msaa", "texturePacks", "carDetail", "ultrawide", "deflicker", "tonemap", "sharpUi", "uiUpscale", "clearSound", "triggerEffects", "showroomRotate", "lookCamera", "gt3Camera", "chaseCamera"]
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

export const fake = (platform, { first = false } = {}) => `(() => {
  const settings = ${JSON.stringify(first ? { ...settings, disc: "", launcherSetup: false, vspec: false } : settings)}
  window.test = { saves: 0, settings, status: null, mods: [], running: false, disc: ${!first}, save: ${!first}, calls: [], slow: {}, interiors: { installed: true, current: true, bytes: 419430400, busy: false }, update: { installed: "1.3.2", latest: "1.3.2", available: false } }
  const copy = (x) => JSON.parse(JSON.stringify(x))
  const told = () => ({ settings: copy(settings), shown: copy(settings), moduleStatus: test.status, platform: "${platform}", version: "1.3.2", paths: { root: "/games/gt4", game: "/games/gt4/app", settings: "/games/gt4/app/gt4.ini", memcard: "/games/gt4/app/memcard/ztune" }, runner: null, bigPicture: false,
    checks: { exe: true, disc: test.disc, discName: test.disc ? "gt4.iso" : "", save: test.save, card: "ztune", running: test.running, openxr: false, specii: false }, options: ${JSON.stringify(options)} })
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
    if (cmd === "gt2.state") return { installed: false, incomplete: false, disc: "" }
    if (cmd === "interiors.state") return copy(test.interiors)
    if (cmd === "interiors.get") return new Promise((done) => { test.gotInteriors = (ok) => { if (ok) Object.assign(test.interiors, { installed: true, current: true }); done({ done: ok, state: copy(test.interiors) }) } })
    if (cmd === "interiors.stop") { test.gotInteriors(false); return null }
    if (cmd === "interiors.remove") { Object.assign(test.interiors, { installed: false, current: false }); return copy(test.interiors) }
    if (cmd === "specii.state") return { disc: null, discName: "", game: "none", running: false }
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
  window.external = { receiveMessage: (f) => { test.in = f }, sendMessage: (text) => { const m = JSON.parse(text); if (m.frame === undefined) setTimeout(async () => test.in(JSON.stringify({ id: m.id, ok: true, result: await answer(m.cmd, m.args) }))) } }
  window.tell = (event, data) => test.in(JSON.stringify({ event, data }))
})()`
