// The launcher's page in headless Chrome, with a stand-in for the launcher behind it: the built-in mods and their options page.
//   node tests/launcher/page.mjs [folder for screenshots]       (CHROME=<command> for another browser)
import { spawn } from "node:child_process"
import { createServer } from "node:http"
import { readFile, mkdir, mkdtemp, rm, writeFile } from "node:fs/promises"
import { execSync } from "node:child_process"
import { homedir } from "node:os"
import path from "node:path"
import { fileURLToPath } from "node:url"

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..")
const shots = process.argv[2]
const types = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".png": "image/png", ".jpg": "image/jpeg" }
const server = createServer(async (q, r) => {
  const name = decodeURIComponent(new URL(q.url, "http://x").pathname)
  for (const dir of ["launcher/GT4Launcher/wwwroot", "assets"]) try {
    const body = await readFile(path.join(ROOT, dir, path.normalize(name)))
    r.writeHead(200, { "content-type": types[path.extname(name)] || "application/octet-stream" }); return r.end(body)
  } catch { }
  r.writeHead(404); r.end()
})
await new Promise((ok) => server.listen(0, "127.0.0.1", ok))
const url = `http://127.0.0.1:${server.address().port}/index.html`

const has = (c) => { try { execSync(c, { stdio: "ignore" }); return true } catch { return false } }
const chrome = process.env.CHROME || ["google-chrome", "chromium", "chrome"].find((c) => has(`command -v ${c}`)) || (has("flatpak info com.google.Chrome") && "flatpak run com.google.Chrome")
if (!chrome) { console.log("page: no Chrome here, not run"); process.exit(0) }
const flat = chrome.startsWith("flatpak"), base = flat ? path.join(homedir(), ".var/app/com.google.Chrome/cache") : "/tmp"
await mkdir(base, { recursive: true })
const home = await mkdtemp(path.join(base, "gt4-page-"))
const port = 20000 + process.pid % 20000
const [cmd, ...first] = chrome.split(" ")
const browser = spawn(cmd, [...first, "--headless=new", "--disable-gpu", "--no-first-run", `--user-data-dir=${home}`, `--remote-debugging-port=${port}`, "--window-size=1280,900", "about:blank"], { stdio: "ignore", detached: true })

// What stands in for Bridge.cs: it keeps the settings it is given and answers as the launcher does.
const fake = (platform) => `
  const settings = ${JSON.stringify({
    profile: "enhanced", resolution: "1920x1080", aspect: "native", renderScale: 0, startType: "original", drivingAids: "game", launcherTheme: "light", vspec: true, evoOff: "", useSpecIIImage: false,
    rygar: false, rygarOff: "", rygarValues: {}, gridCars: 6, lapMultiplier: 1, maxFps: 0, physicsHz: 360, raceGauge: "original", carDetail: "original", uiUpscale: "off", uiFont: "", randomSeed: "",
    hdrPeak: 0, hdrHighlights: 0, hdrPaperWhite: 200, vibrance: 0, wideGamut: 0, ssLightingStrength: 1, paintCoat: 0, wheel: "auto", wheelSteer: "x", wheelThrottle: "", wheelBrake: "", wheelClutch: "", telemetryTarget: "", telemetryFormat: "fm7", tripleResolution: "same", vrResolution: "same", vrMode: "stereo", stickDeadzoneLeft: -1, stickDeadzoneRight: -1,
    wheelRotation: 900, wheelDeadzone: 0, ffbGain: 50, ffbSpring: 100, ffbDamper: 100, ffbConstant: 100, tripleMode: "auto", tripleFov: 0, tripleDiag: 27, tripleDist: 60, tripleBezelMm: 0, tripleGapMm: 0, tripleAngleLeft: 0, tripleAngleRight: 0, tripleCarSize: 0, vrScreenWidth: 3, vrScreenDistance: 3, vrIpd: 0, vrEyeScale: 1, vrHudDistance: 2, vrHudSize: 40 })}
  window.test = { saves: 0, settings, status: null, mods: [], running: false, calls: [] }
  const answer = (cmd, a) => {
    test.calls.push(cmd)
    if (cmd === "save") { test.saves++; Object.assign(settings, JSON.parse(JSON.stringify(a))); settings.rygarValues = a.rygarValues }
    if (cmd === "state" || cmd === "save") return { settings: JSON.parse(JSON.stringify(settings)), moduleStatus: test.status, platform: "${platform}", version: "0", paths: {}, runner: null,
      checks: { exe: true, disc: true, discName: "gt4.iso", save: true, card: "port0", running: false }, options: { profiles: [], resolutions: ["1920x1080"], aspects: [], fps: [0], physicsHz: [60, 360], gridCars: [6], lapMultipliers: [1],
        startTypes: [{ value: "original", name: "Original" }, { value: "standing", name: "Standing" }], drivingAids: [], raceGauges: [{ value: "original", name: "Original", about: "" }], renderScale: [], carDetails: [], uiUpscale: [{ value: "off", name: "Off", scale: 1 }], fonts: [], tripleFov: [], tripleResolutions: [], vrModes: [] } }
    if (cmd === "mods.state") return { mods: JSON.parse(JSON.stringify(test.mods)), loose: 0, running: test.running, disc: true }
    const mods = () => ({ mods: JSON.parse(JSON.stringify(test.mods)), loose: 0, running: test.running, disc: true })
    if (cmd === "mods.choose") {
      const s = test.mods.find((m) => m.name === a.name).switches
      for (const f of s.features) if (a.features && f.key in a.features) f.on = a.features[f.key]
      for (const o of s.options) if (a.options && o.key in a.options) o.value = a.options[o.key]
      return mods()
    }
    if (cmd === "mods.set") { test.mods.find((m) => m.name === a.name).on = a.on; return mods() }
    return {}
  }
  window.external = { receiveMessage: (f) => { test.in = f }, sendMessage: (text) => { const m = JSON.parse(text); if (m.frame === undefined) setTimeout(() => test.in(JSON.stringify({ id: m.id, ok: true, result: answer(m.cmd, m.args) }))) } }
`
let bad = 0, checks = 0
const same = (got, want, what) => { checks++; if (JSON.stringify(got) !== JSON.stringify(want)) { bad++; console.log(`${what}: want ${JSON.stringify(want)}, got ${JSON.stringify(got)}`) } }
try {
  let target
  for (let i = 0; !target && i < 100; i++) { await new Promise((ok) => setTimeout(ok, 100)); try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === "page") } catch { } }
  const ws = new WebSocket(target.webSocketDebuggerUrl)
  await new Promise((ok) => ws.onopen = ok)
  let id = 0; const waits = new Map(), errors = []
  ws.onmessage = (e) => {
    const m = JSON.parse(e.data)
    if (m.id) waits.get(m.id)(m)
    if (m.method === "Runtime.exceptionThrown") errors.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text)
  }
  const send = (method, params = {}) => new Promise((ok) => { waits.set(++id, ok); ws.send(JSON.stringify({ id, method, params })) })
  const js = async (code) => { const r = (await send("Runtime.evaluate", { expression: `(async () => { ${code} })()`, awaitPromise: true, returnByValue: true })).result; if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description); return r.result.value }
  const wait = (ms) => new Promise((ok) => setTimeout(ok, ms))
  const shot = async (name) => { if (shots) { await mkdir(shots, { recursive: true }); await writeFile(path.join(shots, name + ".png"), Buffer.from((await send("Page.captureScreenshot")).result.data, "base64")) } }
  await send("Runtime.enable"); await send("Page.enable")
  await send("Page.addScriptToEvaluateOnNewDocument", { source: fake("linux") })
  await send("Page.navigate", { url })
  for (let i = 0; i < 50 && await js(`return document.readyState`).catch(() => "") !== "complete"; i++) await wait(100) // (a busy computer)
  await wait(700)
  same(errors, [], "errors on the page")
  const said = await js(`return document.getElementById("toast").hidden ? "" : document.getElementById("toast").textContent`)
  same(said, "", "a message at the start")
  if (errors.length || said) throw new Error("the page does not start")

  // the card
  await js(`document.querySelector("[data-tab=mods]").click()`); await wait(100)
  const card = `document.querySelector("#built-in-list .item")`
  same(await js(`return ${card}.querySelector(".title").firstChild.data`), "Rygar Edition", "the card")
  same(await js(`return ${card}.classList.contains("off")`), true, "off at first")
  await shot("mods")
  await js(`${card}.querySelector(".switch").click()`); await wait(400)
  same(await js(`return [test.settings.rygar, test.saves]`), [true, 1], "switched on and saved")

  // the options page
  await js(`${card}.querySelector(".ghost").click()`)
  same(await js(`return [document.getElementById("module-modal").hidden, document.getElementById("module-preset").value]`), [false, "full"], "the page, as shipped")
  same(await js(`return document.querySelectorAll("#module-rows [data-feature]").length`), await js(`return MODULES[0].features.length`), "a row for every feature")
  same(await js(`return document.querySelectorAll("#module-rows [data-option]").length`), await js(`return MODULES[0].options.length`), "a row for every option")
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => n.dataset.note)`), ["start_types"], "what needs a Spec II image")
  await shot("options")
  const slide = (key, v) => js(`const e = document.querySelector('[data-option="${key}"]'); e.focus(); e.value = ${v}; e.dispatchEvent(new Event(e.tagName === "SELECT" ? "change" : "input"))`)
  await slide("penalty_s", 8); await slide("payout", 2.3); await wait(400)
  same(await js(`return test.settings.rygarValues`), { penalty_s: "8", payout: "2.3" }, "the sliders")
  same(await js(`return [document.getElementById("module-preset").value, document.querySelector('[data-option=payout]').closest("label").querySelector("b").textContent]`), ["custom", "x2.3"], "a preset of the player's")
  await slide("penalty_s", 5); await slide("payout", 1.5); await wait(400)
  same(await js(`return [test.settings.rygarValues, document.getElementById("module-preset").value]`), [{}, "full"], "back to normal, nothing kept")
  await js(`document.querySelector('[data-feature=penalties]').click()`); await wait(400)
  same(await js(`return [test.settings.rygarOff, document.querySelector('[data-option=penalty_s]').disabled, document.getElementById("module-preset").value]`), ["penalties", true, "custom"], "a feature off, its option with it")
  await js(`document.getElementById("module-defaults").click()`); await wait(400)
  same(await js(`return test.settings.rygarOff`), "", "restore defaults")

  await js(`document.getElementById("module-tips").click()`); await wait(400)
  await js(`document.getElementById("module-defaults").click()`); await wait(400)
  same(await js(`return [test.settings.rygarValues, document.getElementById("module-preset").value, document.getElementById("module-tips").textContent]`), [{ tips_reset: "1" }, "full", "Tips will show again"], "reset tips: kept by the defaults, no preset of the player's")

  // what the game said, and what is overridden
  await js(`test.status = { rygar: { on: true, notApplied: { payouts: "the menu is not GT4's" } } }; test.settings.startType = "standing"; await refresh()`); await wait(100)
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => [n.dataset.note, n.classList.contains("bad")])`), [["start_types", false], ["payouts", true]], "the notes")
  await shot("notes")
  await js(`document.getElementById("module-on").click()`); await wait(400)
  same(await js(`return [test.settings.rygar, [...document.querySelectorAll("#module-rows [data-feature]")].every((s) => s.disabled)]`), [false, true], "switched off here")
  await js(`setTheme && setTheme("dark")`).catch(() => { })
  await js(`document.documentElement.dataset.theme = "dark"; document.getElementById("module-on").click()`); await wait(400)
  await shot("dark")
  await js(`document.getElementById("module-close").click()`)
  same(await js(`return document.getElementById("module-modal").hidden`), true, "closed")

  // an installed mod with switches of its own, and one it can't be used with
  await js(`
    const mod = (name, o) => ({ name, title: name, author: "Someone", version: "1.0", about: "", on: true, files: 0, bytes: 900, beaten: 0, by: "", adds: [], switches: null, clashes: [], ...o })
    test.mods = [mod("Longer Sundays", { clashes: [{ name: "Shorter Sundays", title: "Shorter Sundays" }], on: false, about: "Sunday Cup races take their time.", switches: {
      features: [{ key: "laps", name: "Longer races", about: "Sunday Cup races run twice their laps", normal: true, on: true }, { key: "cups", name: "Two new cups", about: "", normal: false, on: false }],
      options: [{ key: "bonus", name: "Prize money", about: "", feature: "laps", choices: ["100%", "150%", "200%"], normal: 0, value: "100%" }] } }), mod("Shorter Sundays", { files: 3 })]
    test.status = { "mod:Longer Sundays": { on: true, notApplied: { laps: "there is no am_monday" } } }
    await refresh(); await loadMods()`)
  await wait(300)
  const own = (n) => `document.querySelectorAll("#mod-list .item")[${n}]`
  same(await js(`return [...document.querySelectorAll("#mod-list .item")].map((i) => [i.querySelector(".title").textContent, i.querySelectorAll(".meta")[0].textContent, [...i.querySelectorAll("button.ghost")].map((b) => b.textContent)])`),
    [["Longer Sundays", "by Someone · version 1.0 · 1 KB", ["Options", "Remove"]], ["Shorter Sundays", "by Someone · version 1.0 · 3 files · 1 KB", ["Remove"]]], "the installed mods")
  await js(`${own(0)}.querySelector(".switch").click()`); await wait(200)
  await shot("clash")
  await js(`document.getElementById("confirm-yes").click()`); await wait(300)
  same(await js(`return test.mods.map((m) => m.on)`), [true, false], "switched on in place of the one it can't be used with")
  await js(`${own(0)}.querySelector("button.ghost").click()`); await wait(100)
  same(await js(`return [document.getElementById("module-name").textContent, document.getElementById("module-preset").value, document.getElementById("module-tips").hidden, document.querySelector('[data-feature=cups]').classList.contains("on")]`), ["Longer Sundays", "full", true, false], "its page, as its author made it")
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => n.textContent)`), ["Not all of it was used the last time: there is no am_monday"], "what the game said of it")
  await shot("mod-options")
  await js(`document.querySelector('[data-feature=cups]').click()`); await wait(300)
  await js(`const e = document.querySelector('[data-option=bonus]'); e.value = 1; e.dispatchEvent(new Event("change"))`); await wait(300)
  same(await js(`return [test.mods[0].switches.features.map((f) => f.on), test.mods[0].switches.options[0].value, document.getElementById("module-preset").value]`), [[true, true], "150%", "custom"], "its switch and its option")
  await js(`document.getElementById("module-defaults").click()`); await wait(400)
  same(await js(`return [test.mods[0].switches.features.map((f) => f.on), test.mods[0].switches.options[0].value, document.getElementById("module-preset").value]`), [[true, false], "100%", "full"], "back to its author's")
  await js(`document.getElementById("module-on").click()`); await wait(300)
  same(await js(`return [test.mods[0].on, document.querySelector('[data-feature=laps]').disabled]`), [false, true], "switched off on its page")
  await js(`test.mods = []; await loadMods()`); await wait(200)
  same(await js(`return document.getElementById("module-modal").hidden`), true, "its page goes with it")
  same(errors, [], "errors by the end")
} finally {
  try { process.kill(-browser.pid) } catch { }
  if (flat) try { execSync(`pkill -f -- --user-data-dir=${home}`) } catch { }
  await wait500()
  await rm(home, { recursive: true, force: true }).catch(() => { })
  server.close()
}
async function wait500() { await new Promise((ok) => setTimeout(ok, 500)) }
console.log(`page: ${checks} checks, ${bad} failed`)
process.exit(bad ? 1 : 0)
