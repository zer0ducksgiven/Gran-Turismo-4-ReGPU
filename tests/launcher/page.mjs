// The launcher's page in headless Chrome, with a stand-in for the launcher behind it (stand-in.mjs): the first start, getting
// about with keys and a controller, the experiences, the controls, the wheel's setup, the built-in mods and their options page.
//   node tests/launcher/page.mjs [folder for screenshots]       (CHROME=<command> for another browser)
import { spawn } from "node:child_process"
import { createServer } from "node:http"
import { readFile, mkdir, mkdtemp, rm, writeFile } from "node:fs/promises"
import { execSync } from "node:child_process"
import { homedir } from "node:os"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { fake } from "./stand-in.mjs"

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..")
const shots = process.argv[2]
const types = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".png": "image/png", ".jpg": "image/jpeg", ".webp": "image/webp", ".svg": "image/svg+xml", ".woff2": "font/woff2" }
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
const browser = spawn(cmd, [...first, "--headless=new", "--disable-gpu", "--no-first-run", `--user-data-dir=${home}`, `--remote-debugging-port=${port}`, "--window-size=1280,900", "about:blank"], { stdio: ["ignore", "ignore", "pipe"], detached: true })
let said = ""
browser.stderr.on("data", (d) => { said = (said + d).slice(-3000) })

let bad = 0, checks = 0
const same = (got, want, what) => { checks++; if (JSON.stringify(got) !== JSON.stringify(want)) { bad++; console.log(`${what}: want ${JSON.stringify(want)}, got ${JSON.stringify(got)}`) } }
try {
  let target
  for (let i = 0; !target && i < 600; i++) // (its first start on a computer can take long)
  { await new Promise((ok) => setTimeout(ok, 100)); try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === "page") } catch { } }
  if (!target) throw new Error("Chrome did not start:\n" + said)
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
  await send("Runtime.enable"); await send("Page.enable"); await send("Emulation.setFocusEmulationEnabled", { enabled: true })
  await send("Page.addScriptToEvaluateOnNewDocument", { source: fake("linux") })
  await send("Page.navigate", { url })
  for (let i = 0; i < 50 && await js(`return document.readyState`).catch(() => "") !== "complete"; i++) await wait(100) // (a busy computer)
  await wait(700)
  same(errors, [], "errors on the page")
  const said = await js(`return document.getElementById("toast").hidden ? "" : document.getElementById("toast").textContent`)
  same(said, "", "a message at the start")
  if (errors.length || said) throw new Error("the page does not start")
  same(await js(`return !!document.getElementById("discordStatus").closest(".win-only")`), false, "Discord status hidden on Linux")

  // the arrow is there before anything is touched, on what is pointed at; it goes when the mouse is really moved, and comes back with a key
  const arrowOn = `const c = document.getElementById("cur").getBoundingClientRect(), r = document.activeElement.getBoundingClientRect(); return [document.getElementById("cur").drawn && c.width > 10 && c.left > r.left && c.left < r.right && c.top > r.top - 5 && c.top < r.bottom, document.activeElement !== document.body, getComputedStyle(document.body).cursor === "none"]`
  const mouse = (x, y, type = "mousemove") => js(`document.body.dispatchEvent(new MouseEvent("${type}", { screenX: ${x}, screenY: ${y}, bubbles: true }))`)
  same(await js(arrowOn), [true, true, true], "the arrow at the start")
  await mouse(400, 300); same(await js(arrowOn), [true, true, true], "the arrow, once the window is told where the resting mouse is")
  await mouse(420, 300); same(await js(arrowOn), [false, true, false], "the mouse moved: its own arrow instead")
  await js(`document.activeElement.dispatchEvent(new KeyboardEvent("keydown", { key: "ArrowUp", bubbles: true, cancelable: true })); land()`); await wait(60)
  same(await js(arrowOn), [true, true, true], "a key: the arrow again")

  const pad = (down = [], axes = [0, 0, 0, 0]) => `tell("pads", [{ id: "a", name: "DualSense Wireless Controller", vendor: 0x054c, product: 0x0ce6, axes: ${JSON.stringify(axes)}, buttons: Array.from({ length: 17 }, (_, i) => ${JSON.stringify(down)}.includes(i) ? 1 : 0) }])`
  await js(pad([], [0, 0, 0, .25]))
  await mouse(480, 300)
  await js(`padTick(); ${pad([], [0, 0, 0, .2])}; ${pad([], [0, 0, 0, .25])}`)
  same(await js(arrowOn), [false, true, false], "right stick drift around the scroll threshold leaves the mouse visible on Play")
  await js(pad([], [0, 0, 0, .9]))
  same(await js(arrowOn), [true, true, true], "a deliberate push brings the controller arrow back")
  await mouse(510, 300); await js("padTick()")
  same(await js(arrowOn), [false, true, false], "a held stick cannot take the mouse back on the next poll")
  await js(`${pad()}; ${pad([], [0, 0, 0, -.9])}`)
  same(await js(arrowOn), [true, true, true], "after release the stick can take over again")
  await js(pad())

  // the garage: what the save's Home says, and nowhere a tile that does nothing
  const $ = (id) => `document.getElementById("${id}")`
  const key = async (...names) => { for (const k of names) { await js(`document.activeElement.dispatchEvent(new KeyboardEvent("keydown", { key: "${k}", bubbles: true, cancelable: true }))`); await wait(30) } }
  const focus = `(document.activeElement.dataset.go || document.activeElement.id || document.activeElement.textContent)`
  same(await js(`return [place, ${$("title")}.textContent, ${$("g-days")}.textContent, ${$("g-cars")}.textContent, ${$("g-car")}.firstChild.data, ${$("g-xp")}.textContent, ${$("g-after")}.firstChild.data]`),
    ["home", "Rygar's Garage", "28", "5", "Honda CIVIC SiR-II (EG) '91", "Z-Tune", "Continue from day 28"], "the garage")
  same(await js(`return [...${$("bar")}.children].map((t) => t.dataset.go + (t.dataset.why ? " off" : ""))`), ["home", "ztune", "campaigns", "mods", "saves", "options", "report", "update", "exit"], "the bar, with no update")
  await js(`test.update = { installed: "1.4.0", latest: "1.4.0", name: "GT4 ReGPU 1.4.0", notes: "## New\\n- **Tracks** from mods\\n- Faster crowded races", available: false }; await checkUpdates(true); document.querySelector('#bar [data-go=update]').click()`); await wait(300); await shot("update-latest")
  same(await js(`return [place, $("v-installed").textContent, $("v-latest").textContent, $("update-state").textContent, [...$("notes").querySelectorAll("li")].map((x) => x.textContent), seen($("notes")), !!document.querySelector("#bar [data-go=update] .badge")]`),
    ["update", "1.4.0", "1.4.0", "You're on the latest version.", ["Tracks from mods", "Faster crowded races"], true, false], "the latest version: its page opens all the same, with the release notes")
  await js(`go("home")`); await wait(100)
  await js(`test.update = { installed: "1.3.2", latest: "1.4.0", available: true }; await checkUpdates(true); shellRender()`); await wait(100)
  same(await js(`const t = document.querySelector('#bar [data-go=update]'); return ["why" in t.dataset, !!t.querySelector(".badge")]`), [false, true], "an update")
  same(await js(`return [...document.querySelectorAll("#bar canvas[data-src]")].filter((c) => c.drawn).length`), 9, "a picture on every tile")

  // with the keys alone: down to the bar, along it, into a page, a list, and back
  same(await js(`return ${focus}`), "launch", "the pointer starts on Play")
  await key("ArrowDown")
  same(await js(`return !!document.activeElement.closest("#bar")`), true, "down to the bar")
  const act = `document.activeElement`
  // the sounds that were asked for since the last look, the pointer's own left out
  await js(`window.heard = []; const was = blip; blip = (n) => { const at = said.at; was(n); if (said.at !== at && n !== "cursor") heard.push(n) }`)
  const heard = async () => { const h = await js(`return heard.splice(0)`); await wait(70); return h }
  await js(`document.querySelector('#bar [data-go=options]').focus()`); await key("Enter")
  same(await js(`return [place, [...$("group-list").children].map((b) => b.textContent)]`), ["options", ["Experience", "Graphics", "Sound", "Controls", "Races", "Disc", "Connections", "This launcher", "About"]], "Options, with Graphics and Sound in it")
  same(await js(`const g = $("group-list"); return g.scrollHeight <= g.clientHeight + 1`), true, "all its groups at once")
  await heard()
  // the pointer stays where the player put it, until the player moves it
  same(await js(`return [${focus}, ${act}.className, seen($("bar"))]`), ["options", "cat now", false], "the page has opened with the whole screen, and the pointer is on its list of groups")
  await key("ArrowDown", "Enter")
  same(await js(`return [place, ${focus}, ${act}.className]`), ["options/graphics", "options/graphics", "cat now"], "Graphics opens, and the pointer is still on its group")
  same(await heard(), ["ok"], "going there makes one sound")
  await key("Enter"); same(await js(`return ${focus}`), "quality", "chosen again: into its page")
  await key("ArrowLeft"); same(await js(`return ${focus}`), "options/graphics", "left: back to the group")
  await key("ArrowRight"); same(await js(`return ${focus}`), "quality", "right: into the page as well")
  // left and right only move about; what is chosen is what changes
  const before = await js(`return JSON.stringify(test.settings)`)
  await key("ArrowRight"); await wait(400)
  same(await js(`return [JSON.stringify(test.settings), ${$("quality")}.selectedOptions[0].textContent]`), [before, "High"], "right changes nothing")
  await js(`$("quality").focus()`); await key("ArrowLeft"); same(await js(`return ${focus}`), "options/graphics", "left: the groups again")
  await key("ArrowRight"); same(await js(`return ${focus}`), "quality", "right: back to the row one came from")
  await heard(); await key("Enter"); await wait(600)
  same(await js(`return [layer().id, ${focus}]`), ["picker", "High"], "the list opens on what is chosen")
  await wait(70); await key("Enter"); await wait(70)
  same([await js(`return [layer(), ${focus}]`), await heard()], [[null, "quality"], ["ok", "ok"]], "what was chosen already: the list closes without the way back's sound")
  await key("Enter"); await wait(70); await key("Escape"); same(await heard(), ["ok", "cancel"], "the way back has its own")
  // the picture beside them: there whatever is chosen, and drawn with all of the settings together (preview.js)
  const picture = `const r = [...$("info-view").querySelectorAll("canvas")].filter(seen).map((c) => c.getBoundingClientRect()); return [r.length > 0 && r.every((b) => b.width > 100 && b.height > 60), $("info-view").getBoundingClientRect().right <= $("side").getBoundingClientRect().right, $("side-body").scrollHeight <= $("side-body").clientHeight + 2]`
  for (const q of ["Ultra", "PlayStation 2", "Medium"]) {
    await js(`$("quality").focus()`); await key("Enter")
    await js(`[...$("picker-list").children].find((b) => b.textContent === "${q}").focus()`); await key("Enter"); await wait(400)
    same(await js(`return [layer(), $("quality").selectedOptions[0].textContent, ${focus}]`), [null, q, "quality"], `${q}: picked, and back where the pointer was`)
    same(await js(picture), [true, true, true], `${q}: the picture is still there`)
  }
  same(await js(`return [test.settings.msaa, test.settings.clarity, "why" in ${$("gfx-reset")}.dataset, $("info-count").textContent !== ""]`), [0, true, false, true], "all that a quality is made of")
  await js(`
    window.drawn = async () => { for (let i = 0; i < 200 && (preview.busy || preview.want); i++) await new Promise((r) => setTimeout(r, 20)); return ["whole", "near"].map((k) => { const c = $("pv-" + k).made, d = c.getContext("2d").getImageData(0, 0, c.width, c.height).data; let h = 0; for (let i = 0; i < d.length; i++) h = (h * 31 + d[i]) | 0; return h }) }
    window.plain = { ...state.settings }
    window.draws = async (base, patch, row) => { // which of the two pictures are others with these settings: the whole one, the close one
      const at = async (p) => { Object.assign(state.settings, plain, p); viewShow(row || "quality"); return await drawn() }
      const a = await at(base), b = await at({ ...base, ...patch }), again = await at(base)
      Object.assign(state.settings, plain); viewShow("")
      return [a[0] !== b[0], a[1] !== b[1], JSON.stringify(a) === JSON.stringify(again)]
    }`)
  same(await js(`return toned(60 / 255, 60 / 255, 55 / 255, .3).map(Math.round)`), [49, 49, 42], "the tone mapping gives what the game gave for the same colour")
  const base = { renderScale: 0, nativeLines: true, clarity: true, sharpTextures: false, msaa: 0, carDetail: "high", ssLighting: false, tonemap: false, deflicker: false, gt3Camera: false, chaseCamera: false, aspect: "native", texturePacks: false, sharpUi: true, raceGauge: "original", oldRenderer: false, resolution: "1920x1080", fullscreen: false }
  const lit = { ssLighting: true, ssLightingStrength: 1.5, ssShadows: true, rtShadows: false, paintCoat: 0 }, both = [true, true, true], close = [false, true, true], far = [true, false, true]
  for (const [what, under, patch, want, row] of [
    ["the PS2's resolution", {}, { renderScale: 1 }, both], ["a small window", {}, { resolution: "1280x720" }, close], ["clarity off", {}, { clarity: false }, both], ["deflicker", {}, { deflicker: true }, both],
    ["MSAA", {}, { msaa: 4 }, close], ["sharper textures", {}, { sharpTextures: true }, both], ["GT4's own car models", {}, { carDetail: "original" }, close],
    ["lighting", {}, lit, both], ["its strength", lit, { ssLightingStrength: 2 }, both], ["contact shadows", lit, { ssShadows: false }, both], ["ray-traced shadows", lit, { rtShadows: true }, both], ["clear coat", lit, { paintCoat: .5 }, both],
    ["none of it with the older renderer", { oldRenderer: true }, { ...lit, rtShadows: true, paintCoat: 1, sharpTextures: true }, [false, false, true]],
    ["tone mapping", {}, { tonemap: true }, both],
    ["the race display", {}, { sharpUi: false }, far], ["a gauge", {}, { raceGauge: "sweep" }, far], ["4:3", {}, { aspect: "4:3" }, far], ["the GT3 style camera", {}, { gt3Camera: true }, both], ["Ultracam, pointed at", {}, { chaseCamera: true }, far, "chaseCamera"], ["texture packs, pointed at", {}, { texturePacks: true }, both, "texturePacks"], ["and nowhere else, as what they draw is not known", {}, { texturePacks: true }, [false, false, true]], ["the older renderer", {}, { oldRenderer: true }, both, "oldRenderer"], ["the race display, close", {}, { sharpUi: false }, both, "sharpUi"],
    ["one more on top of many", { ...lit, paintCoat: 1, sharpTextures: true, msaa: 4, tonemap: true, gt3Camera: true }, { rtShadows: true }, both],
  ]) same(await js(`return await draws(${JSON.stringify({ ...base, ...under })}, ${JSON.stringify(patch)}, ${JSON.stringify(row || "")})`), want, `the picture: ${what}`)
  // a gauge is shown in the race as soon as it is pointed at, close up as well; its name and what is said of it are two things
  await js(`change({ raceGauge: "original" }); go("options/graphics/hud"); document.querySelector(".gauge[data-value=original]").focus()`); const gauge0 = await js(`return await drawn()`)
  await js(`document.querySelector(".gauge[data-value=arc]").focus()`)
  const gauge1 = await js(`return await drawn()`)
  same([gauge0[0] !== gauge1[0], gauge0[1] !== gauge1[1], await js(`return [test.settings.raceGauge, $("side-title").textContent, $("help").textContent, seen($("pv-near"))]`)], [true, true, ["original", "Open arc", "Open arc: Bent round the gear", true]], "a gauge that is pointed at")
  // the second picture is there only beside what it shows
  await js(`go("options/graphics/speed"); $("vsync").focus()`); same(await js(`return [seen($("pv-whole")), seen($("pv-near"))]`), [true, false], "one picture beside the frame rate")
  await js(`$("head-xp").focus()`); await wait(50)
  same(await js(`return [seen($("info-view")), seen($("info-pic")), $("side-title").textContent]`), [false, true, "Z-Tune"], "the experience's own picture beside its button")

  // what is greyed can be pointed at like the rest, and says why when it is chosen
  await js(`change({ physicsHz: 360 }); go("options/graphics/speed"); $("frameInterpolation").focus()`); await key("Enter")
  const free = "Races already draw as many pictures as they can, because the physics run at 360 Hz. This option is for physics at 60 Hz."
  same(await js(`return [layer().id, $("confirm-title").textContent, $("confirm-text").textContent, seen(document.querySelector("#confirm [data-choice=no]")), test.settings.frameInterpolation, edit]`),
    ["confirm", "High frame rate races", free, false, false, null], "an option of 60 Hz physics, with 360")
  await key("Enter"); same(await js(`return [layer(), ${focus}]`), [null, "frameInterpolation"], "read, and back on it")
  await js(`$("frameInterpolation").click()`); same(await js(`return [layer().id, $("confirm-title").textContent, test.settings.frameInterpolation]`), ["confirm", "High frame rate races", false], "with the mouse too")
  await key("Escape"); await js(`change({ physicsHz: 60 })`); await wait(20)
  same(await js(`return ["why" in $("frameInterpolation").dataset, $("frameInterpolation").closest(".toggle-row").classList.contains("off")]`), [false, false], "at 60 Hz, it can be changed")
  await js(`change({ physicsHz: 360 })`)
  // everyone's settings were reset by this version: said at the start, until it has been read
  await js(`change({ launcherNotice: "reset" }); resetNotice()`); await wait(600)
  same(await js(`return [layer().id, $("confirm-title").textContent, $("confirm-text").textContent.includes(XP.ztune.name + " uses"), seen(document.querySelector("#confirm [data-choice=no]")), test.settings.launcherNotice]`),
    ["confirm", "Your settings have been reset", true, false, "reset"], "the reset is said")
  await shot("reset-notice"); await key("Escape"); await wait(600)
  same(await js(`resetNotice(); return [layer().id, test.settings.launcherNotice]`), ["confirm", "reset"], "closed without OK: said again at the next start")
  same(await js(`land(); return document.activeElement.id`), "confirm-yes", "what is pointed at stays in the box")
  await wait(600); await key("Enter"); await wait(600)
  same(await js(`await resetNotice(); return [layer(), test.settings.launcherNotice]`), [null, ""], "and not again once it has been read")
  // the lighting, ray tracing and HDR options are out, and GT7's tone mapping is there
  same(await js(`return ["lights", "ssLighting", "ssLightingStrength", "ssShadows", "rtShadows", "paintCoat", "hdr", "hdrPeak", "hdrHighlights", "hdrPaperWhite", "vibrance", "wideGamut", "gt7look"].filter((id) => $(id) || document.querySelector("[data-same=" + id + "]"))`), [], "options that are out")
  same(await js(`go("options/graphics/colour"); return [seen($("tonemap")), [...document.querySelectorAll("#panels > [data-at='options/graphics/colour'] :is(select, input, button)")].length, groupsOf(place).some((g) => /light|hdr/i.test(JSON.stringify(g)))]`), [true, 1, false], "tone mapping alone on its page")
  same(await js(`
    const bad = [], was = place, set = { ...state.settings }
    change({ vspec: false, tonemap: false, telemetry: false, fullscreen: true, physicsHz: 360, tripleMode: "auto" })
    let greyed = 0
    for (const p of [...document.querySelectorAll("#panels > [data-at]")].map((e) => e.dataset.at)) {
      go(p, true); await new Promise((r) => setTimeout(r, 20))
      const all = stops()
      for (const e of document.querySelectorAll("#panels select, #panels input, #panels button")) if (seen(e)) {
        if (e.disabled) bad.push([p, e.id, "can't be pointed at"])
        if (e.dataset.why === undefined) continue
        greyed++
        if (!all.includes(e) || !/[A-Z].{12,}[.]$/.test(e.dataset.why)) bad.push([p, e.id, e.dataset.why])
        focusOn(e, true); press()
        if (!layer() || $("confirm-text").textContent !== e.dataset.why || !$("confirm-title").textContent) bad.push([p, e.id, "says nothing"]); else closeLayer()
      }
    }
    change(set); go(was, true)
    return [greyed > 25, bad]`), [true, []], "every greyed option can be pointed at and says why")

  // a page is looked about in with the right stick, and the view comes back to the pointer when that is moved
  await js(`go("report"); $("panels").style.maxHeight = "40rem"; $("bug-title").focus({ preventScroll: true }); $("panels").scrollTop = 0; keys()`)
  const stick = (y) => js(`padsNow = [{ name: "DualSense", kind: "ps", axes: [0, 0, 0, ${y}], buttons: Array(17).fill(0) }]; readPads = () => { }`)
  same(await js(`return [canScroll($("panels")), $("keys").textContent.includes("Scroll")]`), [true, true], "a page that is longer than its place says so")
  await stick(1); await js("padTick()"); await mouse(550, 300)
  await js(`$("panels").scrollTop = 0`); await wait(100)
  same(await js(`return [using, $("panels").scrollTop]`), ["mouse", 0], "taking over with the mouse stops held-stick scrolling")
  await stick(0); await js("padTick()")
  await stick(1); await wait(500); await stick(0); await wait(30)
  same(await js(`return [$("panels").scrollTop > 100, ${focus}, !!out($("bug-title"))]`), [true, "bug-title", true], "the right stick: the page moves, the pointer doesn't")
  await js(`move(0, 1)`); same(await js(`return [${focus}, out(document.activeElement)]`), ["bug-text", 0], "moved: the view is where the pointer is")
  await js(`$("bug-contact").focus({ preventScroll: true }); $("panels").scrollTop = 0; move(0, -1)`)
  same(await js(`return [${focus}, out(document.activeElement)]`), ["bug-text", 0], "from below as well")
  await js(`$("bug-title").focus({ preventScroll: true }); $("panels").scrollTop = 60; move(0, -1)`)
  same(await js(`return [$("panels").scrollTop, ${focus}]`), [0, "bug-title"], "up from the first row: the words above it")
  await js(`move(0, -1)`); same(await js(`return document.activeElement.classList.contains("cat")`), false, "and never to the group beside it")
  await js(`$("panels").style.maxHeight = ""; go("options"); $("panels").style.maxHeight = "50rem"; focusOn([...document.querySelectorAll(".xp-row")].at(-1), true); for (let i = 0; i < 9 && document.activeElement.matches(".xp-row"); i++) { window.low = $("panels").scrollHeight - $("panels").clientHeight - $("panels").scrollTop; move(0, 1) }`)
  same(await js(`$("panels").style.maxHeight = ""; return low <= 1`), true, "down from the last row: the words under it, before the pointer goes on")
  await js(`change({ launcherSounds: 90 }); go("options/sound"); $("launcherSounds").focus()`); await wait(50)
  // a slider: chosen, changed with the arrows, then kept or put back
  const amount = `Number($("launcherSounds").value)`
  await key("ArrowRight"); same(await js(`return ${amount}`), 90, "a slider that isn't chosen stays as it is")
  await js(`$("launcherSounds").focus()`); await key("Enter", "ArrowRight", "ArrowRight")
  same(await js(`return [${amount}, ${act}.id, $("keys").textContent.includes("Keep")]`), [100, "launcherSounds", true], "chosen: the arrows change it")
  const slider = `(() => { const e = $("launcherSounds"), bg = getComputedStyle(e).backgroundImage; return [e.dataset.end, e.style.getPropertyValue("--n"), (bg.match(/%3Cpath/g) || []).length, bg.includes("8a898e")] })()`
  same(await js(`const row = $("launcherSounds").closest(".field, .toggle-row").getBoundingClientRect(), hole = $("edit").firstChild.getBoundingClientRect()
    return [${slider}, seen($("edit")), Math.abs(hole.top - row.top) < 1 && Math.abs(hole.height - row.height) < 1, getComputedStyle($("cur")).display]`), [["more", "1", 2, true], true, true, "none"], "with an arrow in each of its ends, the one at its limit grey, and the rest darker")
  same(await js(`arrow(-1, 0); const e = $("launcherSounds"), lit = getComputedStyle(e).backgroundImage.includes("255, 243, 214"), way = e.dataset.push; await new Promise((ok) => setTimeout(ok, 200)); const after = ["push" in e.dataset, getComputedStyle(e).backgroundImage.includes("255, 243, 214")]; arrow(1, 0); return [way, lit, ...after]`), ["less", true, false, false], "the arrow that is pressed lights up for a moment")
  await key("ArrowLeft"); same(await js(`return ${slider}.filter((v, i) => i !== 1)`), ["", 2, false], "both arrows again, away from the limit")
  await key("Escape"); await wait(400)
  same(await js(`return [${amount}, place, test.settings.launcherSounds, edit]`), [90, "options/sound", 90, null], "the way back puts it back")
  same(await js(`return [seen($("edit")), ${slider}[2], document.querySelectorAll("[data-end]").length]`), [false, 0, 0], "and the arrows are gone")
  await key("Enter", "ArrowLeft", "Enter"); await wait(400)
  same(await js(`return [${amount}, test.settings.launcherSounds, edit]`), [85, 85, null], "or it is kept")
  await js(`change({ launcherSounds: 80 })`)
  await js(`go("options/graphics/colour"); $("tonemap").focus()`); await wait(50)
  await key("Escape"); same(await js(`return place`), "options/graphics", "from an advanced page back to its simple one")
  await key("Escape"); same(await js(`return place`), "home", "Escape: the garage")
  await heard(); await js(`go("update")`); await wait(70); await js(`document.querySelector('#bar [data-go=home]').click()`)
  same([await js(`return place`), await heard()], ["home", ["ok", "ok"]], "the Play tile isn't a way back")
  // the pointer glides, as GT4's does: 15 % of what is left each sixtieth of a second
  await js(`$("launch").focus()`); await wait(700)
  same(await js(`const from = [glide.x, glide.y]; document.querySelector('#bar [data-go=saves]').focus(); const way = [], x = () => (glide.x - glide.toX) / (from[0] - glide.toX), t = performance.now()
    while (performance.now() - t < 900) { await new Promise(requestAnimationFrame); way.push(x()) }
    const some = way.filter((v) => v > .02 && v < .98); return [some.length > 3, some.every((v, i) => !i || v <= some[i - 1]), glide.x === glide.toX && glide.y === glide.toY, getComputedStyle($("cur")).filter]`), [true, true, true, "none"], "the pointer glides, and leaves nothing behind")
  // leaving is asked first
  await js(`document.querySelector('#bar [data-go=exit]').click()`); await wait(60)
  same(await js(`return [layer().id, $("confirm-title").textContent, test.calls.includes("exit")]`), ["confirm", "Are you sure?", false], "Exit asks")
  await key("Escape"); await wait(60); same(await js(`return [layer(), test.calls.includes("exit")]`), [null, false], "and can be taken back")
  await js(`document.querySelector('#bar [data-go=exit]').click()`); await wait(60); await key("Enter"); await wait(60)
  same(await js(`return test.calls.includes("exit")`), true, "yes: it closes")
  // a controller: what it does shows at once, not at the page's next look
  await js(`go("options", true); ${pad()}`); await wait(50)
  await js(`document.querySelector("#group-list .cat").focus(); ${pad([13])}; window.after = ${act}.textContent; ${pad()}`)
  same(await js(`return [after, using]`), ["Graphics", "ps"], "a press moves the pointer before anything else happens")
  // both sticks tried and set in one box, the pointer left alone
  await js(`go("drive/pad", true)`); await wait(60)
  await js(`[...$("pad-strip").children].find((b) => b.textContent.startsWith("Stick deadzones")).click()`); await wait(60)
  same(await js(`return [layer().id, "why" in $("stickLeft").dataset, ${act}.textContent, $("stickLeft").value]`), ["stick-box", true, "Automatic", "10"], "the sticks, as they are for this controller")
  await js(pad([], [.05, 0, 0, 0])); await wait(50); same(await js(`return [...$("sticks").querySelectorAll(".said b")].map((b) => b.textContent)`), ["The game sees nothing", "The game sees nothing"], "inside the deadzone")
  await js(pad([], [.55, 0, 0, -1])); await wait(50); same(await js(`return [[...$("sticks").querySelectorAll(".said b")].map((b) => b.textContent), Math.round(parseFloat($("sticks").querySelector(".dot").style.transform.slice(10)) / .164), ${act}.textContent]`), [["The game sees 50 %", "The game sees 100 %"], 55, "Automatic"], "a stick moved: shown, and the pointer stays")
  // the mouse, then the controller again: its arrow and its signs come back, there too
  const shown = `[using, document.body.classList.contains("keys"), getComputedStyle($("cur")).display !== "none"]`
  for (const [what, now] of [["the D-pad", pad([13])], ["a stick", pad([], [0, -.9, 0, 0])]]) {
    await js(pad()); await js(`use("mouse")`); same(await js(`return ${shown}`), ["mouse", false, false], "the mouse is used")
    await js(now); await wait(60); same(await js(`return ${shown}`), ["ps", true, true], what + ": the arrow is there again")
  }
  await js(pad()); await js(`[...$("stick-seg").children][1].click()`); await wait(60)
  await js(`$("stickLeft").focus()`); await key("Enter", "ArrowRight", "ArrowRight", "Enter"); await wait(400)
  same(await js(`return [test.settings.stickDeadzoneLeft, test.settings.stickDeadzoneRight, $("sticks").querySelector(".zone").style.width]`), [12, 10, "12%"], "one's own, set there")
  await shot("sticks")
  await js(`$("stick-done").click()`); await wait(60)
  same(await js(`return [layer(), $("pad-strip").children[2].textContent]`), [null, "Stick deadzones12 %, 10 %"], "done, and what was set is said")
  await js(`change({ stickDeadzoneLeft: -1, stickDeadzoneRight: -1 }); go("home", true)`); await wait(400)
  // every page opens, with something to point at, and without a word cut off at its side
  const places = await js(`return [...document.querySelectorAll("#panels > [data-at]")].filter((p) => usable(p)).map((p) => p.dataset.at)`)
  for (const p of places) {
    await js(`go(${JSON.stringify(p)}, true)`); await wait(40)
    same(await js(`const p = document.querySelector("#panels > .panel:not([hidden])"), wide = [...p.querySelectorAll("button, .toggle-title, .cat")].filter((e) => seen(e) && !e.matches(".dcard") && e.scrollWidth > e.clientWidth + 2 && getComputedStyle(e).display !== "inline").map((e) => e.textContent); return [p.dataset.at, $("body").getBoundingClientRect().right <= innerWidth, wide]`), [p, true, []], `the page ${p}`)
  }
  // a small window: the same page, smaller
  for (const [w, h] of [[960, 540], [1280, 800], [3440, 1440]]) {
    await send("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 1, mobile: false }); await wait(60)
    await js(`go("home", true)`); await wait(40)
    same(await js(`const r = $("launch").getBoundingClientRect(), b = $("bar").lastChild.getBoundingClientRect(); return [document.documentElement.scrollHeight <= innerHeight, r.right <= innerWidth, b.right <= innerWidth && b.bottom <= innerHeight]`), [true, true, true], `at ${w} x ${h}`)
  }
  await send("Emulation.clearDeviceMetricsOverride")

  // the experience: only what makes it is set
  await js(`change({ resolution: "2560x1440", ffbGain: 35, rygar: true, vspec: false }); go("options")`); await wait(400)
  await js(`document.querySelector('#xp-list [data-xp=ztune]').click()`); await wait(60)
  same(await js(`return layer() && layer().id`), "confirm", "a change of experience is asked first")
  await js(`${$("confirm-yes")}.click()`); await wait(500)
  same(await js(`return [test.settings.vspec, test.settings.rygar, test.settings.resolution, test.settings.ffbGain, ${$("head-xp-name")}.textContent]`), [true, true, "2560x1440", 35, "Z-Tune"], "the experience, with Rygar Edition and the player's own choices left alone")
  await js(`chooseXp("original")`); await wait(400)
  same(await js(`return [test.settings.profile, test.settings.physicsHz, test.settings.vspec, test.settings.rygar, experience().key]`), ["original", 60, false, true, "original"], "Original: Rygar Edition is the player's own, set in Mods")
  await js(`change({ rygar: false })`); await wait(400)
  await js(`chooseXp("ztune")`); await wait(400)

  // the controller's buttons: the save's until a layout is chosen; what the game wrote (its own page) shows; a save tells what the page was shown
  await js(`go("drive/pad")`); await wait(60)
  same(await js(`return [[...$("pad-lay").children].map((b) => b.textContent), $("pad-lay").querySelector(".on")]`), [["Modern", "Forza", "Bumpers", "Original", "My own…"], null], "the layouts, none chosen yet")
  const job = (b) => `document.querySelector('[data-button=${b}] span').textContent`
  await js(`$("pad-lay").querySelector("[data-layout=forza]").click()`); await wait(400)
  same(await js(`return [test.settings.padLayout, test.shown.padLayout, ${job("circle")}, ${job("square")}, ${job("r2")}]`), ["forza", "", "Shift up", "Shift down", "Accelerate"], "Forza's")
  await js(`$("pad-lay").querySelector("[data-layout=shoulder]").click()`); await wait(400)
  same(await js(`return [test.settings.padLayout, ${job("r1")}, ${job("l1")}]`), ["shoulder", "Shift up", "Shift down"], "the bumpers")
  await js(`document.querySelector("[data-button=circle]").click()`); await wait(60)
  await js(`[...$("picker-list").children].find((b) => b.textContent === "Ghost").click()`); await wait(400)
  same(await js(`return [test.settings.padLayout, test.settings.padButtons.includes("circle:ghost"), test.settings.padButtons.includes("r1:shift_up"), $("pad-lay").querySelector(".on").textContent]`), ["custom", true, true, "My own…"], "a button of one's own")
  await js(`test.settings.padButtons = "circle:nitrous"; await refresh()`); await wait(100)
  same(await js(`return ${job("circle")}`), "Nitrous", "changed in the game")
  // nobody chose one: Z-tune's modern layout while its feature is on, else GT4's own; one that is chosen goes before the feature
  const now = `[$("pad-lay").querySelector(".on").textContent, ${job("cross")}, ${job("r2")}]`, modern = `document.querySelector("[data-evo=modern_pad]")`
  await js(`test.settings.padLayout = "auto"; test.settings.vspec = true; test.settings.evoOff = ""; await refresh()`); await wait(100)
  same(await js(`return ${now}`), ["Modern", "Shift up", "Accelerate"], "nobody's, with Z-tune's modern layout")
  same(await js(`go("ztune/races"); return [${modern}.classList.contains("on"), "why" in ${modern}.dataset]`), [true, false], "its switch is free")
  await js(`change({ evoOff: "modern_pad" }); go("drive/pad")`); await wait(400)
  same(await js(`return ${now}`), ["Original", "Accelerate", "Shift up"], "and GT4's own without it")
  await js(`$("pad-lay").querySelector("[data-layout=modern]").click()`); await wait(400)
  same(await js(`return [test.settings.padLayout, ${now}[0], (go("ztune/races"), ${modern}.classList.contains("on")), ${modern}.dataset.why.startsWith("Your buttons are set in Controls")]`), ["modern", "Modern", true, true], "chosen: the switch says where")
  await js(`change({ evoOff: "", padLayout: "forza" })`); await wait(400)
  same(await js(`return ${modern}.classList.contains("on")`), false, "another layout: it has no part in it")
  await js(`go("drive/pad")`); await wait(60)
  // the controller that is held is the one drawn
  await js(`tell("pads", [{ id: "a", name: "DualSense Wireless Controller", vendor: 0x054c, product: 0x0ce6, axes: [0, 0, 0, 0], buttons: Array(17).fill(0) }])`); await wait(100)
  same(await js(`return document.querySelector(".padpic").dataset.src`), "drive/ps.svg", "a PlayStation controller")
  await js(`tell("pads", [{ id: "b", name: "Xbox Wireless Controller", vendor: 0x045e, product: 0x02fd, axes: [0, 0, 0, 0], buttons: Array(17).fill(0) }])`); await wait(100)
  same(await js(`return document.querySelector(".padpic").dataset.src`), "drive/xb.svg", "an Xbox one")
  await shot("pad")

  // a choice made while the launcher is still answering something else stays, and is saved
  same(await js(`const asked = refresh(); change({ gridCars: 5 }); await asked; const now = state.settings.gridCars; await new Promise((ok) => setTimeout(ok, 400)); return [now, test.settings.gridCars]`), [5, 5], "a choice made during an answer")
  await js(`change({ gridCars: 6 })`); await wait(400)

  // the wheel's setup: it is found, turned, its pedals pressed; what the wheel does moves each step on
  const G29 = { id: "046d_c24f", name: "Logitech G29", vid: 0x46d, pid: 0xc24f, wheel: true, forceFeedback: true, axes: [0, 1, 2, 5], buttons: 25, hats: 1 }
  const wheel = (o = {}) => { const a = [0, 32767, 32767, 0, 0, 32767, 0, 0]; for (const [i, v] of Object.entries(o.a || {})) a[i] = v; const b = Array(25).fill("0"); if (o.b !== undefined) b[o.b] = "1"; return js(`tell("wheel", ${JSON.stringify({ state: { [G29.id]: { a, r: [0, 32767, 32767, 0, 0, 32767, 0, 0], b: b.join(""), h: [-1] } } })})`).then(() => wait(40)) }
  await js(`test.settings.wheel = "auto"; await refresh(); go("drive/wheel/1"); tell("wheel", ${JSON.stringify({ devices: [G29] })})`); await wait(150)
  await wheel(); await wheel({ b: 3 }); await wait(300)
  same(await js(`return [$("wz-ask").textContent, test.settings.wheel]`), ["This is your wheel", "Logitech G29"], "a button on the wheel")
  await wheel(); await js(`go("drive/wheel/2")`); await wheel(); await wheel({ a: { 0: -12000 } }); await wheel({ a: { 0: 12000 } }); await wheel({ a: { 0: 100 } }); await wait(60)
  same(await js(`return [$("wz-ask").textContent, [...$("wz-rows").querySelectorAll(".ok")].length]`), ["Your wheel turns the right way", 3], "left, right and back")
  await wheel({ a: { 0: -16384 } })
  same(await js(`return Math.round(parseFloat($("wz-rim").style.transform.slice(7)))`), -225, "the wheel in the picture turns as the real one does")
  // a wheel that steers on another axis, its X resting at an end; nothing is reported (all 0) until it is first moved (report 134, a MOZA R9)
  for (const end of [-32768, 32767]) {
    const r9 = (a, r) => js(`tell("wheel", ${JSON.stringify({ state: { [G29.id]: { a, r, b: "0".repeat(25), h: [-1] } } })})`).then(() => wait(40))
    const off = Array(8).fill(0), rest = [end, 0, 0, 0, 0, 0, 0, 0], turned = (v) => [end, 0, v, 0, 0, 0, 0, 0]
    await js(`test.bindings.steer = []; go("drive/wheel/1")`); await js(`go("drive/wheel/2")`); await r9(off, off); await r9(turned(-300), rest)
    same(await js(`return $("wz-ask").textContent`), "Turn the wheel to the left", "the first report is no turn, X at " + end)
    await r9(turned(-12000), rest); await r9(turned(12000), rest); await r9(turned(100), rest); await wait(60)
    same(await js(`return [$("wz-ask").textContent, test.bindings.steer]`), ["Your wheel turns the right way", ["046d_c24f/a2"]], "steering on another axis, X at " + end)
  }
  // the same wheel not straight when it is first moved: the game's rest (SettleRest) goes out with it, which is still a turn (reports 135, 140, 141)
  for (const from of [-6000, 6000]) {
    let rest = 0
    const r9 = (v) => { if (!rest) rest = v; else if (v > 0 === rest > 0 && Math.abs(v) > Math.abs(rest)) rest = v; const a = [32767, 0, v, 0, 0, 0, 0, 0]
      return js(`tell("wheel", ${JSON.stringify({ state: { [G29.id]: { a, r: [32767, 0, rest, 0, 0, 0, 0, 0], b: "0".repeat(25), h: [-1] } } })})`).then(() => wait(20)) }
    const off = () => js(`tell("wheel", ${JSON.stringify({ state: { [G29.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "0".repeat(25), h: [-1] } } })})`).then(() => wait(20))
    const turn = async (a, b) => { for (let k = 0; k <= 10; k++) await r9(Math.round(a + (b - a) * k / 10)) }
    await js(`test.bindings.steer = []; go("drive/wheel/1")`); await js(`go("drive/wheel/2")`); await off()
    await turn(from, -30000); await turn(-30000, 30000); await turn(30000, 100); await wait(60)
    same(await js(`return [$("wz-ask").textContent, test.bindings.steer]`), ["Your wheel turns the right way", ["046d_c24f/a2"]], "a wheel first moved from " + from)
    rest = 0; await js(`wmBindings.steer = []; await wmSave(); go("options/controls/bindings")`); await wait(60); await off()
    await js(`wmStartListen(wmTarget("steer"), false)`); await turn(from, 30000); await wait(60)
    same(await js(`return [!!wmListen, test.bindings.steer]`), [false, ["046d_c24f/a2"]], "Bind, first moved from " + from)
  }
  await js(`wmBindings.steer = []; await wmSave(); go("drive/wheel/1")`); await js(`go("drive/wheel/2")`)
  await js(`wz.id = null`); await wheel({ a: { 0: 16384 } })
  same(await js(`return [wz.id, Math.round(parseFloat($("wz-rim").style.transform.slice(7)))]`), [G29.id, 225], "a wheel found after the page was opened")
  await js(`go("drive/wheel/3")`); await wheel(); await wheel(); await wheel({ a: { 1: -30000 } }); await wait(900); await wheel(); await wheel({ a: { 5: -30000 } }); await wait(900)
  same(await js(`return [$("wz-ask").textContent, test.bindings.throttle, test.bindings.brake]`), ["Press the clutch all the way down", ["046d_c24f/a1"], ["046d_c24f/a5"]], "two pedals")
  await wheel(); await wheel({ a: { 2: -30000 } }); await wait(300)
  same(await js(`return [$("wz-ask").textContent, test.bindings.clutch, Math.round(parseFloat($("wz-clutch").style.height))]`), ["Your pedals are ready", ["046d_c24f/a2"], 96], "and the clutch")
  await shot("pedals")
  // the lever: every gate it has, then reverse; one with six forward gears hasn't got a seventh
  const press = (text) => js(`[...$("s-drive").querySelectorAll("button")].find((b) => b.textContent.startsWith(${JSON.stringify(text)})).click()`)
  const gate = async (b) => { await wheel({ b }); await wait(560); await wheel() }
  await js(`go("drive/wheel/4")`); await wheel(); await press("H-shifter")
  for (let i = 0; i < 6; i++) await gate(12 + i)
  same(await js(`return $("wz-ask").textContent`), "Put the lever into 7th gear", "seven gears are asked for")
  await shot("shifter")
  await press("No 7th gear"); await wheel()
  same(await js(`return $("wz-ask").textContent`), "Put the lever into reverse", "then reverse")
  await gate(18)
  same(await js(`return [$("wz-ask").textContent, ["gear1", "gear5", "gear6", "gear7", "gearr"].map((k) => test.bindings[k])]`), ["Your gears are ready", [["046d_c24f/b12"], ["046d_c24f/b16"], ["046d_c24f/b17"], [], ["046d_c24f/b18"]]], "six gears and reverse")
  same(await js(`return $("wz-rows").textContent.includes("✓ Gears 1 to 6 and reverse")`), true, "what is set is said")
  await press("H-shifter")
  for (let i = 0; i < 8; i++) await gate(12 + i)
  same(await js(`return [$("wz-ask").textContent, test.bindings.gear7, test.bindings.gearr]`), ["Your gears are ready", ["046d_c24f/b18"], ["046d_c24f/b19"]], "seven gears and reverse")
  await js(`change({ rygar: false, rygarOn: "" }); go("drive/wheel/6")`); await wait(60)
  same(await js(`return $("wz-more").textContent`), "Turn on Rygar Edition to use Real clutch and gearbox.", "stock setup keeps the clutch automatic")
  await js(`change({ rygar: true, rygarOn: "" }); go("drive/wheel/6")`); await wait(60)
  same(await js(`return $("wz-more").textContent`), "Real clutch and gearbox is off. GT4 works the clutch.", "binding the pedal alone does not enable it")
  await press("Enable real clutch"); await wait(400)
  same(await js(`return [test.settings.rygarOn, $("wz-more").textContent]`), ["gearbox", "Real clutch and gearbox is on. Clutch use depends on the car."], "enable the clutch from wheel setup")
  await js(`change({ rygar: false }); wheelRows()`)
  same(await js(`return [$("wz-more").textContent, $("wz-bt").textContent.includes("Enable real clutch")]`), ["Turn on Rygar Edition to use Real clutch and gearbox.", false], "disabling the mod leaves GT4 in control")
  await js(`change({ rygarOn: "" })`)
  await js(`go("drive/wheel/3")`); await wheel(); await js(`wz.phase = 2; listen()`); await press("No clutch pedal"); await wait(60)
  same(await js(`return [$("wz-ask").textContent, test.bindings.clutch]`), ["Your pedals are ready", []], "no clutch pedal")
  // separate pedals on one USB box pressed gradually over several frames (as a foot does): gas never binds brake too
  const SIMLAB = { id: "30b70001", name: "Sim-Lab XP1 Pedals", vid: 0x30b7, pid: 0x0001, wheel: false, forceFeedback: false, axes: [0, 1, 2], buttons: 0, hats: 0 }
  const sim = (a0 = -32768, a1 = -32768, r0 = -32768, r1 = -32768) => js(`tell("wheel", ${JSON.stringify({
    state: {
      [G29.id]: { a: [0, 32767, 32767, 0, 0, 32767, 0, 0], r: [0, 32767, 32767, 0, 0, 32767, 0, 0], b: "0".repeat(25), h: [-1] },
      [SIMLAB.id]: { a: [a0, a1, -32768, 0, 0, 0, 0, 0], r: [r0, r1, -32768, 0, 0, 0, 0, 0], b: "", h: [] },
    },
  })})`).then(() => wait(35))
  await js(`wmBindings = {}; tell("wheel", ${JSON.stringify({ devices: [G29, SIMLAB] })}); go("drive/wheel/3")`); await sim(); await sim()
  for (const v of [-24000, -10000, 10000, 32767]) await sim(v, -32768)
  same(await js(`return [wz.phase, test.bindings.throttle, test.bindings.brake || [], $("wz-throttle").style.height, $("wz-brake").style.height]`),
    [1, ["30b70001/a0"], [], "100%", "0%"], "pressing the gas pedal steadily binds only throttle, not brake")
  await wait(800); await sim(25000, -32768); await sim(32767, -32768) // still on the gas past the pause: still ignored for brake
  same(await js(`return [wz.phase, test.bindings.brake || []]`), [1, []], "moving the gas pedal further still does not bind brake")
  await sim(-32768, -32768); await sim(-32768, -20000); await sim(-32768, 32767); await wait(100)
  same(await js(`return [$("wz-ask").textContent, test.bindings.throttle, test.bindings.brake]`),
    ["Press the clutch all the way down", ["30b70001/a0"], ["30b70001/a1"]], "brake then binds to its own axis")
  await sim(32767, -32768)
  same(await js(`return [$("wz-throttle").style.height, $("wz-brake").style.height]`), ["100%", "0%"], "gas moves only the throttle bar")
  await sim(-32768, 32767)
  same(await js(`return [$("wz-throttle").style.height, $("wz-brake").style.height]`), ["0%", "100%"], "brake moves only the brake bar")
  // a pedal resting at 0 (half-range 0..32767) reaches 100%, matching wheel.cpp FromRest
  await sim(32767, 0, 0, 0)
  same(await js(`return [$("wz-throttle").style.height, $("wz-brake").style.height]`), ["100%", "0%"], "a 0-resting pedal fills the bar")
  // unbound brake never mirrors throttle when throttle is bound to the wheel's fallback brake axis (a5)
  await js(`wmBindings = { throttle: ["046d_c24f/a5"] }`); await wheel({ a: { 5: -32768 } })
  same(await js(`return [$("wz-throttle").style.height, $("wz-brake").style.height]`), ["100%", "0%"], "unbound brake does not mirror throttle on a5")
  await js(`wmBindings = {}; tell("wheel", ${JSON.stringify({ devices: [G29] })})`)
  await js(`go("drive/wheel/5")`); await wait(60)
  await js(`[...$("wz-bt").children].find((b) => b.textContent === "Pull").click()`); await wait(150)
  same(await js(`return [test.calls.includes("wheel.pull"), $("wz-ask").textContent]`), [true, "Did the wheel pull to the left?"], "the pull")
  await js(`[...$("wz-rows").querySelectorAll("button")].find((b) => b.textContent === "No, right").click()`); await wait(400)
  same(await js(`return test.settings.ffbInvert`), true, "the other way: the forces turn round")
  await js(`go("drive/wheel/6")`); await wait(60); await shot("wheel")
  await js(`driveDone()`); await wait(60)
  same(await js(`return place`), "options/controls", "done: back at Controls")

  // wheel buttons navigate the launcher everywhere: bound buttons and the picked wheel's own defaults, without firing on pads or during Bind
  const wheelState = (devs) => js(`tell("wheel", ${JSON.stringify({ state: devs })})`).then(() => wait(40))
  const g29 = (o = {}) => { const b = Array(25).fill("0"); if (o.b !== undefined) b[o.b] = "1"; return { a: [0, 32767, 32767, 0, 0, 32767, 0, 0], r: [0, 32767, 32767, 0, 0, 32767, 0, 0], b: b.join(""), h: [o.h ?? -1] } }
  const DS_DI = { id: "054c0ce6", name: "DualSense Wireless Controller", vid: 0x054c, pid: 0x0ce6, wheel: false, forceFeedback: false, axes: [0, 1, 2, 5], buttons: 14, hats: 1 }
  await js(`go("home", true); test.watches = []; test.settings.wheel = "auto"; wmBindings = {}; tell("wheel", ${JSON.stringify({ devices: [G29, DS_DI] })}); $("launch").focus(); use("mouse")`)
  await wheelState({ [G29.id]: g29(), [DS_DI.id]: g29() })
  // a gamepad reported by DirectInput (not a wheel, no bindings) must not drive wheel navigation
  await wheelState({ [G29.id]: g29(), [DS_DI.id]: g29({ h: 18000, b: 0 }) }); await wheelState({ [G29.id]: g29(), [DS_DI.id]: g29() })
  same(await js(`return [place, ${focus}, using]`), ["home", "launch", "mouse"], "a non-wheel DirectInput pad does not fire wheel navigation")
  // default wheel hat down moves from Play to the bar, and wheel Cross opens the focused tile; Circle goes back
  await wheelState({ [G29.id]: g29({ h: 18000 }) }); await wheelState({ [G29.id]: g29() })
  same(await js(`return [!!document.activeElement.closest("#bar"), using]`), [true, "ps"], "wheel hat down moves to the bar and shows PS prompts")
  await js(`document.querySelector('#bar [data-go=options]').focus()`)
  await wheelState({ [G29.id]: g29({ b: 0 }) }); await wheelState({ [G29.id]: g29() })
  same(await js(`return place`), "options", "wheel Cross opens Options")
  await wheelState({ [G29.id]: g29({ b: 4 }) }); await wheelState({ [G29.id]: g29() })
  same(await js(`return place`), "options/graphics", "wheel R1 advances group")
  await wheelState({ [G29.id]: g29({ b: 5 }) }); await wheelState({ [G29.id]: g29() })
  same(await js(`return place`), "options", "wheel L1 goes back a group")
  await wheelState({ [G29.id]: g29({ b: 2 }) }); await wheelState({ [G29.id]: g29() })
  same(await js(`return place`), "home", "wheel Circle returns to Home")
  // custom wheel_bindings.ini buttons override defaults and work anywhere in the launcher (even on a non-wheel device like a button box)
  const BOX = { id: "1234abcd", name: "Sim Button Box", vid: 0x1234, pid: 0xabcd, wheel: false, forceFeedback: false, axes: [], buttons: 8, hats: 0 }
  await js(`tell("wheel", ${JSON.stringify({ devices: [G29, BOX] })}); wmBindings = { down: ["1234abcd/b0"], cross: ["1234abcd/b1"], circle: ["1234abcd/b2"] }; $("launch").focus()`)
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "00000000", h: [] } })
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "10000000", h: [] } })
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "00000000", h: [] } })
  same(await js(`return !!document.activeElement.closest("#bar")`), true, "bound button on a separate device navigates down")
  await js(`document.querySelector('#bar [data-go=options]').focus()`)
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "01000000", h: [] } })
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "00000000", h: [] } })
  same(await js(`return place`), "options", "bound Cross opens Options")
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "00100000", h: [] } })
  await wheelState({ [G29.id]: g29(), [BOX.id]: { a: Array(8).fill(0), r: Array(8).fill(0), b: "00000000", h: [] } })
  same(await js(`return place`), "home", "bound Circle goes back to Home")
  // pressing wheel Cross on Bind in Wheel buttons starts listening, releasing and pressing Cross binds Cross without firing nav
  await js(`wmBindings = {}; tell("wheel", ${JSON.stringify({ devices: [G29] })}); go("options/controls/bindings"); wmLoaded = true; wmDrawRows()`); await wait(60)
  await wheelState({ [G29.id]: g29() })
  await js(`[...document.querySelectorAll(".wm-row")].find((r) => r.querySelector(".what").textContent === "Cross").querySelector(".primary").focus()`)
  await wheelState({ [G29.id]: g29({ b: 0 }) }) // presses Bind via wheel Cross
  same(await js(`return wmListen && wmListen.key`), "cross", "wheel Cross activates Bind")
  await wheelState({ [G29.id]: g29() }) // release Cross
  await wheelState({ [G29.id]: g29({ b: 0 }) }) // press Cross again to bind it
  same(await js(`return [wmListen, test.bindings.cross, place]`), [null, ["046d_c24f/b0"], "options/controls/bindings"], "releasing and pressing Cross binds it without triggering navigation")
  await wheelState({ [G29.id]: g29() })
  // wheel watch starts at launcher startup (before visiting Controls) and restarts after the game exits
  await js(`go("home", true); test.watches = []; test.running = true; await refresh(); test.running = false; await refresh()`)
  same(await js(`return test.watches.some((w) => w && w.on === true)`), true, "wheel watch restarts when the game exits")
  await js(`wmBindings = {}; go("options/controls", true)`)

  // Mods: Z-tune first, then what belongs to it, the first party mod, and the player's own
  await js(`change({ rygar: false, vspec: true, evoOff: "" }); go("mods")`); await wait(400)
  same(await js(`return [place, [...$("group-list").children].map((b) => b.textContent)]`), ["mods/installed", ["Your mods"]], "Mods: what the player installed")
  await js(`go("ztune")`); await wait(100)
  same(await js(`return [place, [...$("group-list").children].map((b) => b.textContent)]`), ["ztune", ["Z-tune", "GT Mode rules", "Cars and parts", "Menus", "Races", "Spec II content", "Randomizer", "Rygar Edition"]], "Z-tune's own page and its groups")
  same(await js(`return [seen($("bar")), seen($("head-back")), document.querySelectorAll("[data-evo]").length === EVO_FEATURES.length]`), [false, true, true], "the whole screen for it, a way back, and every feature on one of its pages")
  // Controls are in Options, Report a bug has a tile
  await js(`go("options")`); await wait(60); same(await js(`return [...$("group-list").children].some((b) => b.dataset.go === "options/controls")`), true, "Controls in Options")
  await js(`go("options/controls"); document.querySelector('#panels [data-go="options/controls/pad"]').click()`); await wait(60)
  same(await js(`return [place, $("title").textContent]`), ["options/controls/pad", "Controls, advanced"], "its advanced pages")
  await js(`back()`); await wait(60); same(await js(`return place`), "options/controls", "and back to it")
  await js(`go("report")`); await wait(120); same(await js(`return getComputedStyle($("side")).visibility`), "visible", "what a report sends is told, from a page without help too")
  await js(`go("home"); delete wasOn.report; const t = document.querySelector('#bar [data-go=report]'); t.focus(); t.click()`); await wait(120)
  same(await js(`return [place, seen($("bug-title")), document.activeElement.id]`), ["report", true, "bug-title"], "the tile opens the form")
  await js(`back()`); await wait(60); same(await js(`return [place, document.activeElement.dataset.go]`), ["home", "report"], "and back to its tile")
  // the memory cards: each a card to be seen, and what is done with one in its own box
  await js(`go("saves")`); await wait(150)
  same(await js(`return [[...document.querySelectorAll("#card-list .mc b")].map((b) => b.textContent), document.querySelector("#card-list .on b").textContent, $("side-title").textContent, [...document.querySelectorAll("#card-list canvas")].map((c) => c.dataset.src)]`),
    [["ztune", "port0", "New card"], "ztune", "ztune", ["icons/card_gt4.svg", "icons/card_empty.svg"]], "the cards")
  await js(`const c = document.querySelectorAll("#card-list .mc")[1]; c.focus(); c.click()`); await wait(150)
  same(await js(`return [document.querySelector("#card-list .on b").textContent, document.activeElement.className, $("side-title").textContent]`), ["port0", "mc on", "port0"], "another one picked: the pointer stays on it")
  await js(`$("card-manage").click()`); await wait(60); await js(`$("card-delete").click()`); await wait(60)
  same(await js(`return [layer().id, $("card-modal").hidden]`), ["confirm", false], "Delete asks first")
  await js(`$("confirm-yes").click()`); await wait(150); same(await js(`return layer()`), null, "and closes the card's box: it doesn't go on with the next card")
  // a Spec II save: imported, offered to be converted, and the new card shown with what came of it
  await js(`test.specCard = { name: "Mcd001", bytes: 1540000, lastSaved: "2026-12-20T08:55:00", active: false, gt4: false, saves: ["Gran Turismo 4 (Spec II)"], specii: true, speciiActive: false, cheats: null }; test.calls = []; $("card-import").click()`); await wait(200)
  same(await js(`return [layer().id, $("confirm-title").textContent, $("side-title").textContent, seen($("card-convert"))]`), ["confirm", "This is a Spec II save", "Mcd001", true], "a Spec II save imported: converting it is offered")
  await shot("specii-card")
  await js(`$("confirm-yes").click()`); await wait(250)
  same(await js(`return [layer().id, $("convert-title").textContent, $("convert-info").children[3].textContent, [...$("convert-notes").querySelectorAll(".meta, .names")].map((x) => x.textContent), seen($("convert-disc")), document.activeElement.id]`),
    ["convert-box", "Converted: Mcd001 Z-tune", "8,874,400", ["Replays and ghosts stay on the Spec II card: Z-tune can't play them.", "Parts Z-tune doesn't have: the stock ones are fitted instead. (6)", "Mini Cooper 1.3i '98: turbo kit, Mercedes-Benz SL 600 '04: gearbox, Audi TT Coupe 3.2 quattro '03: tyres, and 3 more", "Paint numbers changed, so that cars keep their colour."], true, "convert-disc"], "what came of it: what is gone before what is only different")
  same(await js(`const d = document.querySelector(".convert-dialog").getBoundingClientRect(), b = $("convert-play").getBoundingClientRect(); return [d.bottom <= innerHeight, b.bottom <= d.bottom]`), [true, true], "its box fits, buttons and all")
  await shot("specii-converted")
  await js(`$("convert-play").click()`); await wait(200)
  same(await js(`return [layer(), $("side-title").textContent, $("card-convert-box").hidden, test.calls.filter((c) => c.startsWith("saves.") && c !== "saves.list")]`), [null, "Mcd001 Z-tune", true, ["saves.import", "saves.convertSpecII", "saves.use"]], "and it is played")
  await js(`[...document.querySelectorAll("#card-list .mc")].find((c) => c.textContent.includes("Mcd001") && !c.textContent.includes("Z-tune")).click()`); await wait(150)
  same(await js(`return [$("side-title").textContent, seen($("card-convert")), test.calls.includes("saves.useSpecII")]`), ["Mcd001", true, false], "the Spec II card is still there, and picking it starts nothing in a Spec II that isn't installed")
  await js(`$("card-convert").click()`); await wait(200); await js(`$("convert-disc").click()`); await wait(150)
  same(await js(`return [layer(), place]`), [null, "ztune/specii"], "its disc is chosen on Z-tune's page")
  await send("Emulation.setDeviceMetricsOverride", { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false }); await js(`change({ rygar: true }); go("ztune/rygar", true)`); await wait(150); await shot("rygar")
  // (with the gearbox on, its own option comes too: the page's longest)
  await js(`change({ rygarOn: "gearbox" }); go("ztune/rygar", true)`); await wait(150); await shot("rygar-gearbox")
  same(await js(`return [canScroll($("panels")), $("panels").scrollHeight - $("panels").clientHeight]`), [false, 0], "Rygar Edition's page with everything on needs no scrolling")
  await js(`change({ rygar: false, rygarOn: "" })`)
  // nobody has to scroll
  await send("Emulation.setDeviceMetricsOverride", { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false })
  same(await js(`change({ rygar: true }); const long = []; for (const e of document.querySelectorAll("#panels > [data-at]")) { const p = e.dataset.at; if (p === "options/controls/bindings" || !groupsOf(p).includes(e)) continue; go(p, true); await new Promise((r) => setTimeout(r, 40)); for (const b of $("panels").querySelectorAll(".range-field > span b")) { const i = b.closest(".range-field").querySelector("input"); if (!seen(i)) continue; const x = b.getBoundingClientRect(), y = i.getBoundingClientRect(); if (x.left < y.left - 2 || x.right > y.right + 2 || Math.abs(x.top + x.height / 2 - y.top - y.height / 2) > 3) long.push([p, i.id || i.dataset.option, "its figure is elsewhere"]) }; if (canScroll($("panels"))) long.push([p, $("panels").scrollHeight, $("panels").clientHeight]) } change({ rygar: false }); go("ztune", true); return long`), [], "a page that has to be scrolled, or a slider's figure that isn't on it")
  await send("Emulation.clearDeviceMetricsOverride")
  await js(`$("head-back").click()`); await wait(60); same(await js(`return [place, seen($("bar"))]`), ["home", true], "back: Play and the bar"); await js(`go("ztune")`); await wait(60)
  const first = `document.querySelector("[data-evo-group]")`, says = `[$("evo-count").textContent, $("evo-all").textContent, ${first}.previousElementSibling.textContent, ${first}.textContent, [...${first}.closest(".evo-group").querySelectorAll("[data-evo]")].every((s) => s.classList.contains("on"))]`
  const all = await js(`return EVO_FEATURES.length`), some = await js(`return EVO_FEATURES.filter((f) => f.group === ${first}.dataset.evoGroup).length`)
  same(await js(`return ${says}`), [`All ${all} on`, "Turn all off", `All ${some} on`, "Turn all off", true], "each group says what is on, and all is")
  await js(`change({ evoOn: "engine_sounds" })`); await wait(50) // (a feature of 0.11: forgotten with the next switch)
  await shot("ztune")
  await js(`${first}.closest(".evo-group").querySelector("[data-evo]").click()`); await wait(50)
  same(await js(`return ${says}`), [`${all - 1} of ${all} on`, "Turn all on", `${some - 1} of ${some} on`, "Turn all on", false], "one of them off")
  await js(`${first}.click()`); await wait(50); await js(`${first}.click()`); await wait(50)
  same(await js(`return ${says}`), [`${all - some} of ${all} on`, "Turn all on", "All off", "Turn all on", false], "a whole group off")
  await js(`$("evo-all").click()`); await wait(400)
  same(await js(`return [test.settings.evoOff, test.settings.evoOn, $("evo-count").textContent]`), ["", "", `All ${all} on`], "and everything on")
  // from a switch on the right, left goes to the groups; from what stands beside another button, to that first
  // the cockpit's mirrors: off until asked for, on their own switch, and only with the cockpit view on
  const mirrors = `document.querySelector("[data-cockpit-mirrors]")`, glass = `[${mirrors}.classList.contains("on"), state.settings.cockpitMirrors]`
  await js(`change({ vspec: true, evoOff: "" })`); await wait(50)
  same(await js(`return ${glass}`), [false, "off"], "the cockpit's mirrors: off by default")
  await js(`${mirrors}.click()`); await wait(50)
  same(await js(`return ${glass}`), [true, "on"], "turned on")
  await js(`change({ evoOff: "cockpits" })`); await wait(50)
  same(await js(`return ${glass}`), [false, "on"], "without the cockpit view: shown off, and left as it was")
  const cabins = `document.querySelector("[data-interiors]")`, says3d = `${cabins}.textContent`
  same(await js(`return ${says3d}`), "Remove", "the 3D interiors: there")
  const none = `Object.assign(test.interiors, { installed: false, current: false }); interiors = { ...test.interiors }`, gets = `test.calls.filter((c) => c === "interiors.get").length`
  await js(`${none}; change({ vspec: false })`); await wait(50)
  same(await js(`return [${gets}, ${cabins}.hasAttribute("data-why")]`), [0, true], "without Z-tune: not downloaded")
  await js(`change({ evoOff: "cockpits", vspec: true })`); await wait(50)
  same(await js(`return ${gets}`), 0, "nor without the cockpit view")
  await js(`change({ wantInteriors: false, evoOff: "" })`); await wait(50)
  same(await js(`return [${gets}, ${says3d}]`), [0, "Download (400 MB)"], "nor for a player who said no")
  await js(`change({ wantInteriors: true })`); await wait(50)
  same(await js(`return [${gets}, ${says3d}]`), [1, "Stop (0%)"], "with Z-tune: by themselves")
  await js(`${cabins}.click()`); await wait(50)
  same(await js(`return [${gets}, ${says3d}, state.settings.wantInteriors]`), [1, "Download (400 MB)", false], "stopped: a no that is kept")
  await js(`interiorsAsked = false; ${cabins}.click()`); await wait(50); same(await js(`return ${gets}`), 2, "pressed: asked for once"); await js(`tell("interiors", { p: .25 })`); await wait(50)
  same(await js(`return [${says3d}, ${cabins}.closest(".evo-row").dataset.tip]`), ["Stop (25%)", "Downloading 100 of 400 MB. You can leave this page."], "how far it is")
  await js(`${cabins}.click()`); await wait(50)
  same(await js(`return ${says3d}`), "Download (400 MB)", "stopped")
  await js(`${cabins}.click()`); await wait(50); await js(`test.gotInteriors(true)`); await wait(50)
  same(await js(`return ${says3d}`), "Remove", "there")
  same(await js(`return state.settings.wantInteriors`), true, "and wanted again")
  await js(`test.interiors.current = false; interiors = { ...test.interiors }; renderInteriors()`)
  same(await js(`return ${says3d}`), "Update (400 MB)", "newer ones"); await js(`test.interiors.current = true; interiors = { ...test.interiors }; renderInteriors()`)
  await js(`change({ evoOff: "", cockpitMirrors: "follow" })`); await wait(50)
  same(await js(`return ${glass}`), [true, "follow"], "the game's Follow is on too")
  await js(`${mirrors}.click()`); await wait(50)
  same(await js(`return ${glass}`), [false, "off"], "and turned off")
  await js(`go("ztune/rules"); document.querySelectorAll("[data-evo]")[1].focus()`); await key("ArrowLeft")
  same(await js(`return document.activeElement === document.querySelectorAll("[data-evo]")[0]`), true, "left: the other column"); await key("ArrowLeft")
  same(await js(`return ${focus}`), "ztune/rules", "then the groups"); await js(`go("ztune")`); await wait(60)
  await js(`$("evo-all").focus()`); await key("ArrowLeft"); same(await js(`return ${focus}`), "evo-story-open", "left: the button beside it"); 
  await key("Enter"); await wait(300); await shot("ztune-story")
  same(await js(`const d = document.querySelector("#evo-story .dialog").getBoundingClientRect(); return [seen($("evo-story")), Number($("evo-story-count").textContent) === EVO_FEATURES.length, d.top >= 0 && d.bottom <= innerHeight]`), [true, true, true], "why it is called Z-tune: the features counted, all of it on the screen")
  await key("Escape"); await wait(300); same(await js(`return ${focus}`), "evo-story-open", "and back to its button")
  await key("ArrowLeft"); same(await js(`return ${focus}`), "ztune", "then the groups")

  // Rygar Edition's own page
  await js(`go("ztune/rygar"); test.saves = 0`); await wait(60)
  same(await js(`return [$("rygar").classList.contains("on"), [...document.querySelectorAll("#panels > .panel:not([hidden]) *")].filter((e) => seen(e) && e.matches("button, select, input, p")).map((e) => e.id), layer()]`), [false, ["rygar"], null], "off at first, and only its switch is there")
  await js(`$("rygar").click()`); await wait(1200)
  same(await js(`const d = document.querySelector("#rygar-warning .dialog").getBoundingClientRect(); return [test.settings.rygar, layer() && layer().id, $("rygar-warning-ok").disabled, seen($("rygar-warning-ring")), d.top >= 0 && d.bottom <= innerHeight]`), [true, "rygar-warning", true, true, true], "first enable opens the performance warning modal with disabled countdown button")
  await shot("rygar-warning-countdown")
  await key("Escape"); await wait(100)
  same(await js(`return [layer() && layer().id, $("rygar-warning-ok").disabled]`), ["rygar-warning", true], "warning modal cannot be dismissed before the 3s countdown finishes")
  await wait(2000)
  same(await js(`return [layer() && layer().id, $("rygar-warning-ok").disabled, seen($("rygar-warning-ring")), document.activeElement.id]`), ["rygar-warning", false, false, "rygar-warning-ok"], "after 3s OK becomes enabled and focused")
  await shot("rygar-warning-ready")
  await js(`$("rygar-warning-ok").click()`); await wait(400)
  same(await js(`return [layer(), test.settings.rygar, test.settings.rygarWarningSeen]`), [null, true, true], "closing the warning modal marks it as seen")
  same(await js(`return [document.getElementById("module-modal").hidden, document.getElementById("module-preset").value, seen($("module-rows"))]`), [true, "full", true], "its options, as shipped")
  same(await js(`return document.querySelectorAll("#module-rows [data-feature]").length`), await js(`return MODULES[0].features.length`), "a row for every feature")
  same(await js(`return document.querySelectorAll("#module-rows [data-option]").length`), await js(`return MODULES[0].options.length`), "a row for every option")
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => n.dataset.note)`), ["start_types"], "what needs a Spec II image")
  await shot("options")
  const slide = (key, v) => js(`const e = document.querySelector('[data-option="${key}"]'); e.focus(); e.value = ${v}; e.dispatchEvent(new Event(e.tagName === "SELECT" ? "change" : "input"))`)
  await slide("penalty_s", 8); await slide("payout", 2.3); await slide("dealer_cars", 1); await wait(400)
  same(await js(`return test.settings.rygarValues`), { penalty_s: "8", payout: "2.3", dealer_cars: "real_car" }, "the sliders and car preview choice")
  same(await js(`return [document.getElementById("module-preset").value, document.querySelector('[data-option=payout]').closest("label").querySelector("b").textContent]`), ["custom", "x2.3"], "a preset of the player's")
  await slide("penalty_s", 5); await slide("payout", 1.5); await slide("dealer_cars", 0); await wait(400)
  same(await js(`return [test.settings.rygarValues, document.getElementById("module-preset").value]`), [{}, "full"], "back to normal, nothing kept")
  // the pictures of the used cars: a download of their own, with the edition by themselves
  const pics = `$("car-photos")`, saysPics = `${pics}.textContent`, asks = `test.calls.filter((c) => c === "photos.get").length`
  same(await js(`return ${saysPics}`), "Remove", "the car pictures: there")
  await js(`Object.assign(test.photos, { installed: false, current: false }); photos = { ...test.photos }; change({ wantCarPhotos: false })`); await wait(50)
  same(await js(`return [${asks}, ${saysPics}]`), [0, "Download (200 MB)"], "not downloaded for a player who said no")
  await js(`change({ wantCarPhotos: true, rygarValues: { dealer_cars: "real_car" } })`); await wait(50)
  same(await js(`return [${asks}, ${pics}.hasAttribute("data-why")]`), [0, true], "nor for one who sees the real cars")
  await js(`change({ rygarValues: {}, rygar: false })`); await wait(50); same(await js(`return ${asks}`), 0, "nor without the edition")
  await js(`change({ rygar: true })`); await wait(50)
  same(await js(`return [${asks}, ${saysPics}]`), [1, "Stop (0%)"], "with the edition: by themselves")
  await js(`tell("photos", { p: .25 })`); await wait(50)
  same(await js(`return [${saysPics}, ${pics}.closest(".module-option").dataset.tip]`), ["Stop (25%)", "Downloading 50 of 200 MB. You can leave this page."], "how far they are")
  await shot("photos")
  await js(`${pics}.click()`); await wait(50)
  same(await js(`return [${saysPics}, state.settings.wantCarPhotos]`), ["Download (200 MB)", false], "stopped: a no that is kept")
  await js(`${pics}.click()`); await wait(50); await js(`test.gotPhotos(true)`); await wait(50)
  same(await js(`return [${saysPics}, ${asks}, state.settings.wantCarPhotos]`), ["Remove", 2, true], "asked for: there, and wanted again")
  await js(`document.querySelector('[data-feature=penalties]').click()`); await wait(400)
  same(await js(`return [test.settings.rygarOff, 'why' in document.querySelector('[data-option=penalty_s]').dataset, document.getElementById("module-preset").value]`), ["penalties", true, "custom"], "a feature off, its option with it")
  await js(`document.getElementById("module-defaults").click()`); await wait(400)
  same(await js(`return test.settings.rygarOff`), "", "restore defaults")

  await js(`document.getElementById("module-tips").click()`); await wait(400)
  await js(`document.getElementById("module-defaults").onclick()`); await wait(400)
  same(await js(`return [test.settings.rygarValues, document.getElementById("module-preset").value, document.getElementById("module-tips").textContent]`), [{ tips_reset: "1" }, "full", "Tips will show again"], "reset tips: kept by the defaults, no preset of the player's")

  // what the game said, and what is overridden
  await js(`test.status = { rygar: { on: true, notApplied: { payouts: "the menu is not GT4's" } } }; test.settings.startType = "standing"; await refresh()`); await wait(100)
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => [n.dataset.note, n.classList.contains("bad")])`), [["start_types", false], ["payouts", true]], "the notes")
  await js(`test.settings.startType = "rolling"; await refresh()`); await wait(100)
  same(await js(`return document.querySelector('.module-note[data-note=start_types]').textContent`), "Every race rolls, in two files: the start type is set to rolling (Enhancements)", "a rolling start for every race is the edition's too")
  await js(`test.settings.startType = "standing"; await refresh()`); await wait(100)
  await shot("notes")
  // every option and button says what it does, on every page that has room for it
  same(await js(`
    const mute = [], was = place
    for (const p of [...document.querySelectorAll("#panels > [data-at]")].map((e) => e.dataset.at)) {
      go(p, true)
      if (!seen($("side")) || $("info").hidden) continue
      await new Promise((r) => setTimeout(r, 30))
      for (const e of stops().filter((x) => x.closest("#panels") && !x.matches(".xp-row, [data-url]"))) { about(e); if ($("info-text").textContent.length < 25) mute.push([p, titleOf(e), $("info-text").textContent]) }
    }
    go(was, true)
    return mute`), [], "an option without an explanation")
  await js(`$("rygar").focus(); $("rygar").click()`); await wait(400)
  same(await js(`return [test.settings.rygar, seen($("module-body")), ${focus}]`), [false, false, "rygar"], "switched off here: all of it goes, the pointer stays on the switch")
  await js(`$("rygar").click()`); await wait(400)
  same(await js(`return [test.settings.rygar, layer()]`), [true, null], "switched on again: warning modal does not reappear once seen")
  await js(`go("mods/installed")`)
  same(await js(`return [seen($("module-rows")), modulePage]`), [false, null], "gone with its page")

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
  same(await js(`return [document.getElementById("module-name").textContent, document.getElementById("module-preset").value, document.getElementById("module-tips").hidden, document.querySelector('[data-feature=cups]').classList.contains("on")]`), ["Longer Sundays", "full", true, false], "its box, as its author made it")
  same(await js(`return [...document.querySelectorAll("#module-rows .module-note:not([hidden])")].map((n) => n.textContent)`), ["Not all of it was used the last time: there is no am_monday"], "what the game said of it")
  await shot("mod-options")
  await js(`document.querySelector('[data-feature=cups]').click()`); await wait(300)
  await js(`const e = document.querySelector('[data-option=bonus]'); e.value = 1; e.dispatchEvent(new Event("change"))`); await wait(300)
  same(await js(`return [test.mods[0].switches.features.map((f) => f.on), test.mods[0].switches.options[0].value, document.getElementById("module-preset").value]`), [[true, true], "150%", "custom"], "its switch and its option")
  await js(`document.getElementById("module-defaults").click()`); await wait(400)
  same(await js(`return [test.mods[0].switches.features.map((f) => f.on), test.mods[0].switches.options[0].value, document.getElementById("module-preset").value]`), [[true, false], "100%", "full"], "back to its author's")
  await js(`document.getElementById("module-on").click()`); await wait(300)
  same(await js(`return [test.mods[0].on, 'why' in document.querySelector('[data-feature=laps]').dataset]`), [false, true], "switched off on its page")
  await js(`test.mods = []; await loadMods()`); await wait(200)
  same(await js(`return document.getElementById("module-modal").hidden`), true, "its page goes with it")

  // a category is never split between two columns
  const split = await js(`const out = []; let seenPieces = 0
    for (const p of document.querySelectorAll("#panels > .panel[data-way]")) { go(p.dataset.at); await new Promise((ok) => setTimeout(ok, 60)); if (p.hidden) continue
      for (const e of p.querySelectorAll(".piece, .evo-group")) if (seen(e)) { seenPieces++; if (e.getClientRects().length > 1) out.push(place + ": " + e.firstElementChild.textContent) } }
    return [out, seenPieces > 8]`)
  same(split, [[], true], "each category in one column")

  // the right button goes back, as Esc does
  const right = async (x = 640, y = 450) => { for (const type of ["mousePressed", "mouseReleased"]) await send("Input.dispatchMouseEvent", { type, x, y, button: "right", clickCount: 1 }); await wait(120) }
  await js(`go("options/graphics/hud")`); await wait(100); const under = await js(`return plainOf("options/graphics/hud") || "home"`)
  await right(); same(await js(`return place`), under, "right-click: the page before")
  await js(`go("options"); askBox("Sure?", "A question")`); await wait(100); await right(5, 5)
  same(await js(`return [place, layer()]`), ["options", null], "right-click: closes the box, and stays on the page")
  await js(`go("options/graphics")`); await wait(100); const at = await js(`const s = [...document.querySelectorAll("select")].find((s) => seen(s)); if (!s) return null; s.scrollIntoView({ block: "center" }); const r = s.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]`)
  if (at) { await right(...at); same(await js(`return [layer(), place !== "options/graphics"]`), [null, true], "right-click on a list: back, and the list stays shut") }
  await js(`go("options/controls/bindings"); wmListen = { key: "none", until: Date.now() + 9000 }`); await wait(60); await right(5, 5)
  same(await js(`return place`), "options/controls/bindings", "right-click while a control waits for a button: not back"); await js(`wmListen = null; go("home")`); await wait(60)
  await right(); same(await js(`return place`), "home", "right-click at home: nowhere to go")

  // a new player: the disc, the experience, how to drive, and an empty garage
  const { identifier } = (await send("Page.addScriptToEvaluateOnNewDocument", { source: fake("windows", { first: true }) })).result
  await send("Page.navigate", { url: url + "?first" }); await wait(900)
  same(await js(arrowOn), [true, true, true], "the arrow at the first start")
  same(await js(`return [place, [...document.querySelectorAll("#disc-rows .cardrow")].map((r) => r.lastChild.className)]`), ["start/disc", ["st ok", "st bad"]], "the discs found")
  await shot("first-disc")
  // only images the game can't use: the pointer isn't on one of them
  await js(`window.kept = found; found = kept.filter((f) => !f.good).map((f) => ({ ...f, name: "A_very_long_name_of_a_disc_image_that_someone_gave_it_for_no_reason_V3.iso" })); await discPage()`); await wait(60)
  same(await js(`const r = document.querySelector("#disc-rows .cardrow"); return [document.activeElement.textContent, $("disc-head").textContent, r.scrollWidth <= r.clientWidth + 1]`), ["Choose a file…", "Found, but not the disc the game needs", true], "no disc that can be used")
  await js(`found = kept; await discPage()`); await wait(60)
  await js(`document.querySelectorAll("#disc-rows .cardrow")[1].click()`); await wait(60)
  same(await js(`return place`), "start/disc", "another region's disc isn't taken")
  await js(`document.querySelector("#disc-rows .cardrow").click()`)
  for (let i = 0; i < 40 && await js(`return place`) !== "start/xp"; i++) await wait(100)
  same(await js(`return [place, $("xp-name").textContent.replace("Recommended", ""), !!$("xp-name").querySelector(".rec")]`), ["start/xp", "", true], "the experiences, the recommended one first")
  await shot("first-experience")
  same(await js(`return [$("xp-name").textContent, $("xp-name").firstChild.alt, $("xp-name").firstChild.getAttribute("src")]`), ["Recommended", "Z-Tune", "ztune_title.svg"], "Z-Tune, its logo for a title")
  same(await js(`return [...$("xp-seg").children].map((b) => b.dataset.xp)`), ["enhanced", "ztune"], "no mods among the experiences, and Original and Original HD only in Options")
  await key("Enter"); await wait(400)
  same(await js(`return [place, test.settings.vspec, test.settings.rygar]`), ["start/drive", true, false], "chosen")
  await js(`document.querySelector("#start-cards").children[0].click()`); await wait(60)
  same(await js(`return [place, $("pad-lay").querySelector(".on").textContent]`), ["drive/pad", "Modern"], "a controller: the modern buttons, unless another is chosen")
  same(await js(`return document.activeElement.textContent`), "Looks good", "and the way on is one press away")
  await js(`driveDone()`); await wait(500)
  same(await js(`return [place, test.settings.launcherSetup, test.settings.padLayout, $("g-car").firstChild.data, $("g-after").firstChild.data, $("bar").hidden]`), ["home", true, "modern", "Your garage is empty", "Start a new career", false], "home, with an empty garage")
  await shot("first-garage")
  await send("Page.removeScriptToEvaluateOnNewDocument", { identifier })

  // someone who has played before keeps what they have: only a disc that isn't where it was is asked for
  const comeBack = async (before) => {
    const { identifier } = (await send("Page.addScriptToEvaluateOnNewDocument", { source: fake("windows") + `;${before}` })).result
    await send("Page.navigate", { url: "about:blank" }); await send("Page.navigate", { url })
    for (let i = 0; i < 100 && !await js(`return typeof place === "string" && place !== "" && !!state`).catch(() => false); i++) await wait(50)
    await send("Page.removeScriptToEvaluateOnNewDocument", { identifier })
  }
  // a new player whose disc the installer asked for: only the other two questions, and no way back to a page never seen
  const fresh = `test.save = false; test.settings.launcherSetup = false; test.settings.padLayout = ""`, until = async (p) => { for (let i = 0; i < 60 && await js(`return place`) !== p; i++) await wait(100) }
  await comeBack(fresh); await until("start/xp"); await wait(60)
  const stepsNow = `[...$("steps").children].filter(seen).map((e) => e.textContent + (e.className === "now" ? " *" : ""))`
  same(await js(`return [place, ${stepsNow}, $("keys").textContent.includes("Back")]`), ["start/xp", ["1 Experience *", "2 Controls"], false], "the installer's disc: not asked for again, and no step")
  await key("Escape"); await wait(60); same(await js(`return place`), "start/xp", "nothing before it to go back to")
  await key("Enter"); await wait(400); same(await js(`return [place, ${stepsNow}]`), ["start/drive", ["1 Experience", "2 Controls *"]], "on to the controls")
  await key("Escape"); await wait(60); same(await js(`return place`), "start/xp", "and back to the experience")
  await comeBack(`${fresh}; test.badDisc = true`); await until("start/disc")
  same(await js(`return [place, ${stepsNow}.length]`), ["start/disc", 3], "an image the game can't use: asked for after all")

  const theirs = `test.settings.msaa = 4; test.settings.padLayout = ""`, kept = `test.settings.msaa, test.settings.padLayout, test.settings.launcherSetup`
  await comeBack(`${theirs}; test.save = false`)
  same(await js(`return [place, ${kept}]`), ["home", 4, "", true], "a card with no save: not a new player")
  await comeBack(`${theirs}; test.settings.launcherSetup = false`); await wait(500)
  same(await js(`return [place, ${kept}]`), ["home", 4, "", true], "a save, and no questions answered yet: not a new player either, and that is remembered")
  await comeBack(`${theirs}; test.disc = false`)
  same(await js(`return [place, seen($("steps")), $("keys").textContent.includes("Back")]`), ["start/disc", false, true], "the disc is gone: it is asked for, without the other questions")
  await key("Escape"); same(await js(`return place`), "home", "back: the garage, without a disc")
  await js(`$("launch").click()`); await wait(100); same(await js(`return [place, seen($("steps"))]`), ["start/disc", false], "Play asks for it")
  await js(`document.querySelector("#disc-rows .cardrow").click()`)
  for (let i = 0; i < 60 && await js(`return place`) !== "home"; i++) await wait(100)
  await wait(400); same(await js(`return [place, ${kept}]`), ["home", 4, "", true], "chosen: straight to the garage, everything as it was")
  // the first screens again, from Options: the experience they have already changes nothing, another one does
  await js(`go("options/launcher"); $("setup-again").click()`); await wait(60); same(await js(`return [place, seen($("steps"))]`), ["start/disc", true], "all of the questions again")
  await js(`go("start/xp", true)`); await wait(60); await js(`[...$("xp-seg").children].find((b) => b.dataset.xp === xpNow).click()`); await wait(400)
  same(await js(`return [place, xpNow, ${kept}]`), ["start/drive", "ztune", 4, "", true], "the same experience: nothing is reset")
  await js(`driveDone()`); await wait(400); same(await js(`return [place, ${kept}]`), ["home", 4, "", true], "nor are the buttons")
  await js(`go("start/xp", true)`); await wait(60); await js(`[...$("xp-seg").children].find((b) => b.dataset.xp === "enhanced").click()`); await wait(400)
  same(await js(`return [test.settings.msaa, test.settings.vspec]`), [0, false], "another one: its own")
  // the soundtrack: Europe asks for that disc first, and stays off without it
  {
    const choose = (v) => js(`go("options/sound"); $("soundtrack").value = "${v}"; $("soundtrack").onchange({ target: $("soundtrack") }); await new Promise((r) => setTimeout(r, 500)); return [test.settings.soundtrack, $("soundtrack").value, $("europe-disc").textContent, $("europe-status").textContent]`)
    same(await choose("europe"), ["usa", "usa", "None chosen", ""], "Europe, and no disc picked")
    await js(`test.europe = "bad"`)
    same(await choose("europe"), ["usa", "usa", "None chosen", "This is the American disc."], "Europe, with the wrong disc")
    await js(`test.europe = "/games/eu.iso"`)
    same(await choose("europe"), ["europe", "europe", "eu.iso", ""], "Europe, with its disc")
    await send("Emulation.setDeviceMetricsOverride", { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false }); await wait(150)
    await shot("soundtrack")
    same(await js(`return [seen($("europe-pick")), $("panels").scrollHeight - $("panels").clientHeight]`), [true, 0], "its disc is shown, and the page needs no scrolling")
    await js(`test.europe = null`)
    same(await choose("usa"), ["usa", "usa", "eu.iso", ""], "USA again")
    same(await choose("europe"), ["europe", "europe", "eu.iso", ""], "and Europe without being asked again")
  }

  // a Mac: nothing it hasn't got is offered anywhere, and nothing speaks of a Windows program
  {
    const { identifier } = (await send("Page.addScriptToEvaluateOnNewDocument", { source: fake("mac") })).result
    await send("Page.navigate", { url: "about:blank" }); await send("Page.navigate", { url })
    for (let i = 0; i < 100 && !await js(`return typeof place === "string" && place !== "" && !!state`).catch(() => false); i++) await wait(50)
    await wait(300)
    const groups = async (at) => js(`go("${at}"); await new Promise((r) => setTimeout(r, 60)); return [...$("group-list").children].map((b) => b.dataset.go || b.textContent)`)
    same(await groups("options"), ["options", "options/graphics", "options/sound", "options/controls", "options/race", "options/disc", "options/connections", "options/launcher", "options/about"], "Mac: Options")
    same(await groups("options/graphics/picture"), ["options/graphics/picture", "options/graphics/speed", "options/graphics/hud", "options/graphics/cameras"], "Mac: Graphics, Advanced")
    same(await js(`go("options/controls"); await new Promise((r) => setTimeout(r, 60)); return $("ctl-cards").childElementCount`), 2, "Mac: a controller and the keyboard, no wheel")
    same(await js(`go("options/graphics/speed"); await new Promise((r) => setTimeout(r, 60)); $("perfOverlay").click(); await new Promise((r) => setTimeout(r, 400)); return [seen($("perfOverlay")), test.settings.perfOverlay]`), [true, true], "Mac: the FPS counter")
    same(await js(`const out = []; for (const p of document.querySelectorAll("#panels > [data-at]")) { if (!usable(p)) continue; go(p.dataset.at); await new Promise((r) => setTimeout(r, 40)); for (const e of document.querySelectorAll("#panels *, #side *")) if (seen(e) && e.closest(".win-only, .not-mac")) { out.push(p.dataset.at); break } } return out`), [], "Mac: a page with something the Mac hasn't got")
    same(await js(`return [...document.querySelectorAll("[data-tip], [data-help]")].filter((e) => !e.closest(".win-only, .not-mac")).flatMap((e) => [e.dataset.tip, e.dataset.help]).filter((t) => t && /gt4pc\\.exe|your PC|this PC/.test(t))`), [], "Mac: words of a Windows PC")
    await send("Page.removeScriptToEvaluateOnNewDocument", { identifier })
  }
  // on Windows an update is installed from its page (report 121: its button was off in the page itself, which nothing took back)
  await comeBack("")
  const button = `[$("update-apply").disabled, $("update-apply").dataset.why || ""]`
  await js(`go("update", true)`); same(await js(`return ${button}`), [false, "You have the latest version."], "no update: its button says why not")
  await js(`test.update = { installed: "1.3.2", latest: "1.4.0", available: true, hasPatch: true, patchBytes: 2e7 }; await checkUpdates(true)`)
  same(await js(`return ${button}`), [false, ""], "an update: its button can be pressed")
  await js(`state.checks.running = true; renderUpdate()`)
  same(await js(`return [$("update-apply").dataset.why, /close it to install/.test($("update-state").textContent)]`), ["The game is running. Close it first.", true], "the game running: the page says why the button waits")
  await js(`state.checks.running = false; renderUpdate()`); same(await js(`return ${button}`), [false, ""], "the game closed: it can be pressed again")
  await js(`$("update-apply").click()`); await wait(100); await js(`$("confirm-yes").click()`); await wait(200)
  same(await js(`return [test.calls.includes("update.apply"), $("update-status").textContent, ...${button}]`), [true, "Installed 3 files.", false, "You have the latest version."], "it is installed")

  // ---- campaigns: the list to play from, and the Campaign creator (a stand-in for the game's helper)
  await comeBack(""); await until("home"); await wait(400)
  const pointed = `(document.activeElement.querySelector(".n")?.firstChild.textContent || document.activeElement.getAttribute("aria-label") || document.activeElement.textContent)`
  const settled = async () => { for (let i = 0; i < 100; i++) { await wait(30); if (await js(`return !cr || !cr.running && !cr.queue.length`)) break } await wait(40) }
  const to = async (label) => { await js(`[...document.querySelectorAll("#cr-rows button, #cr-rows input, #cr-submit")].find((b) => (b.querySelector(".n")?.textContent || b.textContent) === ${JSON.stringify(label)}).focus()`); await settled() }
  const enter = async () => { await key("Enter"); await settled() }
  const esc = async () => { await key("Escape"); await settled() }
  const at2 = `[$("title").textContent, ${pointed}]`
  await js(`document.querySelector('#bar [data-go=campaigns]').click()`); await wait(300)
  same(await js(`return [place, $("title").textContent, seen($("bar")), seen($("head-back")), [...$("cm-rows").querySelectorAll(".n")].map((n) => n.firstChild.textContent), ${pointed}, $("side-title").textContent]`),
    ["campaigns", "Campaigns", false, true, ["Original GT Mode", "Rookie Road", "Group B Years"], "Original GT Mode", "Original GT Mode"], "the campaigns")
  await key("ArrowDown"); await wait(30)
  same(await js(`return [$("side-title").textContent, [...$("cm-side").querySelectorAll("button")].map((b) => b.textContent)]`), ["Rookie Road", ["New game", "Continue", "Delete", "Continue", "Delete"]], "the panel follows the campaign pointed at")
  await shot("campaigns")
  await key("ArrowRight"); same(await js(`return ${pointed}`), "New game", "right: to its buttons")
  await key("ArrowLeft"); same(await js(`return ${pointed}`), "Rookie Road", "left: back to it")
  await key("Enter"); same(await js(`return ${pointed}`), "New game", "chosen: on its first button")
  await key("Enter"); await wait(200)
  same(await js(`return test.played`), [{ id: "rookie_road", slot: null }], "a new game")
  await js(`$("cm-side").querySelectorAll(".cm-save button")[2].click()`); await wait(200)
  same(await js(`return test.played.at(-1)`), { id: "rookie_road", slot: "slot2" }, "a saved game is continued")
  await js(`$("cm-side").querySelectorAll(".cm-save button")[1].click()`); await wait(60)
  same(await js(`return [layer().id, $("confirm-title").textContent]`), ["confirm", "Delete this save?"], "deleting is asked first")
  await key("Enter"); await wait(300)
  same(await js(`return [test.calls.includes("campaign.deleteSave"), $("cm-side").querySelectorAll(".cm-save").length]`), [true, 1], "and then done")
  await js(`$("cm-rows").querySelectorAll(".cm-row")[2].focus()`); await wait(30)
  same(await js(`const b = $("cm-side").querySelector("button"); b.focus(); b.click(); return [b.dataset.why, layer().id]`), ["Enable rally_pack for this disc in Mods.", "confirm"], "a campaign that can't be played says why")
  await key("Escape")

  // the creator: by keys alone, down and back
  await js(`test.crDelay = 250; $("cm-creator").click()`); await wait(60)
  same(await js(`return [place, $("cr-rows").textContent, $("keys").textContent.includes("Back")]`), ["campaigns/creator", "Reading your disc…", true], "while the disc is read")
  await shot("creator-loading")
  await js(`test.crDelay = 0`); await wait(400); await settled()
  same(await js(`return ${at2}`), ["Campaign creator", "New campaign"], "its first page")
  await shot("creator-list")
  await enter()
  same(await js(`return [${at2}, seen($("cr-submit")), $("cr-submit").textContent]`), [["New campaign", "Starting point"], true, "Create and edit campaign"], "a new campaign, its button pinned")
  await to("Name"); await enter()
  same(await js(`return [layer().id, $("confirm-title").textContent, $("confirm-input").value, $("confirm-input").maxLength, document.activeElement.id]`), ["confirm", "Campaign name", "My campaign", 200, "confirm-input"], "a name is typed in a box")
  await js(`$("confirm-input").value = "Sunday drivers"`); await enter()
  same(await js(`return [layer(), ${pointed}, $("cr-rows").textContent.includes("Sunday drivers"), $("cr-note").textContent, $("confirm-input").maxLength]`), [null, "Name", true, "Saved", 32], "the name, saved")
  await shot("creator-new")
  await to("Create and edit campaign"); await enter()
  same(await js(`return [${at2}, $("head-camp").textContent, $("side-title").textContent, $("cr-details").querySelectorAll(".d-fact").length > 4]`), [["Edit campaign", "Events"], "Sunday drivers", "Events", true], "the overview, with its panel")
  await shot("creator-overview")
  await key("ArrowDown"); await settled()
  same(await js(`return [$("side-title").textContent, $("help").textContent.startsWith("Dealers")]`), ["Dealers", true], "the panel follows the pointer")
  await key("ArrowUp"); await enter()
  same(await js(`return ${at2}`), ["Edit campaign / Events", "Opponents"], "a page down, with where it came from")
  await enter(); same(await js(`return [layer().id, ${pointed}]`), ["picker", "Event's own"], "a choice opens its list")
  await key("ArrowDown", "Enter"); await settled()
  same(await js(`return [layer(), document.activeElement.querySelector(".v").textContent]`), [null, "1"], "chosen")
  await shot("creator-events")
  await esc(); same(await js(`return ${at2}`), ["Edit campaign", "Events"], "back: the row one came from")
  await enter(); await to("Beginner Events"); await enter()
  for (let i = 0; i < 26; i++) { await key("ArrowDown"); await wait(10) }
  await settled()
  const hall = await js(`return [${pointed}, $("panels").scrollTop, out(document.activeElement), document.documentElement.scrollHeight <= innerHeight]`)
  same([hall[0].startsWith("2"), hall[1] > 100, hall[2], hall[3]], [true, true, 0, true], "a long hall: the rows scroll, the page doesn't")
  await shot("creator-hall")
  await enter(); await esc()
  same(await js(`return [${pointed}, Math.abs($("panels").scrollTop - ${hall[1]}) < 80, out(document.activeElement)]`), [hall[0], true, 0], "back: the same row, where it was")
  await enter()
  same(await js(`return [$("title").textContent, $("keys").textContent.includes("Add bonus car")]`), [`Beginner Events / ${hall[0].replace(/^\d+\. /, "")}`, false], "an event")
  await to("Prizes")
  same(await js(`return [$("keys").textContent.includes("Add bonus car"), !!document.querySelector(".cr-more")]`), [true, true], "a row with another action says so")
  await key("x"); await settled()
  same(await js(`return [test.sent.at(-1).cmd, document.activeElement.querySelector(".v").textContent]`), ["other", "2 cars in draw"], "X: the other action")
  await js(`tell("pads", [{ id: "a", name: "DualSense Wireless Controller", vendor: 0x054c, product: 0x0ce6, axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, (_, i) => i === 2 ? 1 : 0) }])`); await wait(60)
  await js(`tell("pads", [])`); await settled()
  same(await js(`return [document.activeElement.querySelector(".v").textContent, ${pointed}]`), ["3 cars in draw", "Prizes"], "Square on a controller as well")
  await key("ArrowRight"); same(await js(`return document.activeElement.className`), "cr-more", "right: its ... button")
  await enter(); same(await js(`return [test.sent.at(-1).cmd, document.activeElement.className]`), ["other", "cr-more"], "and it can be pressed")
  await key("ArrowLeft", "ArrowDown"); await settled()
  await enter(); await key("ArrowRight", "ArrowRight"); await wait(100); await enter(); await settled()
  same(await js(`return [document.activeElement.type, document.activeElement.value, $("cr-rows").querySelector(".range-field b").textContent, test.sent.filter((c) => c.cmd === "slide").at(-1).value]`), ["range", "14", "14,000 km", .14], "a slider")
  await enter(); await key("ArrowLeft"); await wait(100); await esc()
  same(await js(`return [document.activeElement.value, $("cr-rows").querySelector(".range-field b").textContent, place]`), ["14", "14,000 km", "campaigns/creator"], "back while it is held puts it as it was, and leaves the page")
  await key("ArrowDown"); await settled(); await enter()
  same(await js(`return document.activeElement.querySelector(".switch").className`), "switch", "Off/On is a switch, turned with one press")
  await shot("creator-event")
  // presses made faster than the answers: none goes to a page the player hasn't seen, and back walks one page each
  await to("Race 1"); await js(`test.crDelay = 150; test.sent = []`)
  await key("Enter", "Enter", "Enter"); await wait(600); await settled()
  same(await js(`return [$("title").textContent.endsWith("/ Race 1"), test.sent.filter((c) => c.cmd === "press").length, test.sent.every((c) => c.cmd === "focus" || c.cmd === "press" ? typeof c.rev === "number" : true)]`), [true, 1, true], "three fast presses open one page")
  await shot("creator-race")
  await to("Laps"); await wait(200); await enter(); await wait(200)
  same(await js(`return [layer().id, $("confirm-input").inputMode]`), ["confirm", "numeric"], "a number")
  await js(`const i = $("confirm-input"); i.value = "1a2"; i.dispatchEvent(new Event("input"))`)
  same(await js(`return $("confirm-input").value`), "12", "digits only")
  await enter(); await wait(300)
  await to("Course"); await wait(200); await enter(); await wait(300)
  same(await js(`return $("title").textContent`), "Race 1 / Choose a course", "the course picker")
  await to("Suzuka Circuit Reverse"); await wait(300)
  same(await js(`const i = $("cr-details").querySelector(".d-course img"); return [i && i.getAttribute("src"), i && i.complete && i.naturalWidth > 0]`), ["courses/suzuka.png", true], "a course's photo (a reversed one has its plain one's)")
  await shot("creator-picker")
  await to("A course with no photo"); await wait(500)
  same(await js(`return [$("cr-details").querySelector(".d-course img"), $("cr-details").querySelector("figcaption").textContent]`), [null, "A course with no photo"], "without a photo, its name")
  await js(`test.sent = []`); await key("Escape", "Escape", "Escape"); await wait(900); await settled()
  same(await js(`return [$("title").textContent, test.sent.filter((c) => c.cmd === "back").length]`), [`Events / Beginner Events`, 3], "three fast backs walk three pages")
  await js(`test.crDelay = 0`)
  await esc(); await esc()
  same(await js(`return ${at2}`), ["Edit campaign", "Events"], "back at the overview")
  await to("Remove campaign"); await enter()
  same(await js(`return [layer().id, $("confirm-title").textContent, $("confirm-text").textContent, document.activeElement.textContent, $("confirm-yes").textContent]`), ["confirm", "Remove campaign?", "Sunday drivers\nIts files go from the mod.", "Keep it", "Remove"], "a question, the safe answer first")
  await shot("creator-question")
  await esc()
  same(await js(`return [layer(), test.sent.filter((c) => c.cmd === "answer").at(-1).yes, ${pointed}, document.querySelector("#confirm [data-choice=no]").textContent]`), [null, false, "Remove campaign", "Cancel"], "cancelled")
  await to("Export ZIP"); await enter(); await wait(200)
  same(await js(`return [test.picked, test.sent.at(-1), $("cr-note").textContent]`), [{ mode: "save", name: "my_campaign.zip", filters: [["Campaign ZIP", "zip"]] }, { cmd: "file", path: "C:/out/my_campaign.zip" }, "Exported C:/out/my_campaign.zip"], "a file is asked of the launcher")
  await to("Test campaign"); await enter(); await wait(200)
  same(await js(`return [test.tested, test.sent.at(-1), $("cr-note").textContent]`), [{ campaign: "my_campaign", folder: "C:/temp/gt4-test" }, { cmd: "launched", error: null }, "The test game started."], "a test game")
  await js(`test.testFails = "The game is running. Close it first."`); await enter(); await wait(200)
  same(await js(`return [test.sent.at(-1).error, $("cr-note").className]`), ["The game is running. Close it first.", "cr-note bad"], "one that can't start says why")
  await to("Check campaign"); await js(`test.crFail = "That campaign ID is already in use."`); await enter(); await wait(200)
  same(await js(`return [$("cr-note").textContent, $("cr-note").className, $("title").textContent]`), ["That campaign ID is already in use.", "cr-note bad", "Edit campaign"], "a refusal: said, and the page stays")
  // the helper dies: said, with a way to try again
  await js(`test.crDead = true`); await to("Events"); await enter(); await wait(200)
  same(await js(`return [$("cr-rows").querySelector(".error").textContent, document.activeElement.id]`), ["The campaign editor stopped. Try again.", "cr-again"], "the helper stops")
  await shot("creator-error")
  await js(`test.crDead = false`); await enter(); await wait(200)
  same(await js(`return $("title").textContent`), "Edit campaign", "and again")
  // every size: nothing off the page, rows and panel side by side, the button in sight
  for (const [w, h] of [[1920, 1080], [1280, 720], [960, 540]]) {
    await send("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 1, mobile: false }); await wait(150)
    const fits = `const p = $("panels"), s = $("side").getBoundingClientRect(), b = $("body").getBoundingClientRect(), wide = [...document.querySelectorAll("#cr-rows .cr-row, #cr-rows .cr-head, #cm-rows .cr-row")].filter((e) => e.scrollWidth > e.clientWidth + 2).map((e) => e.textContent); return [document.documentElement.scrollHeight <= innerHeight, p.scrollWidth <= p.clientWidth + 1, s.right <= innerWidth && b.right < s.left && b.bottom <= innerHeight - 1, wide]`
    await settled(); same(await js(fits), [true, true, true, []], `the overview at ${w} x ${h}`); await shot(`${w}-overview`)
    await to("Events"); await enter(); await shot(`${w}-events`); await to("Beginner Events"); await enter(); same(await js(fits), [true, true, true, []], `a hall at ${w} x ${h}`); await shot(`${w}-hall`)
    await to("1. Sunday Cup"); await enter(); await to("Prizes"); same(await js(fits), [true, true, true, []], `an event at ${w} x ${h}`); await shot(`${w}-event`)
    await to("Race 1"); await enter(); same(await js(fits), [true, true, true, []], `a race at ${w} x ${h}`); await shot(`${w}-race`)
    await esc(); await esc(); await esc(); await esc()
    await esc(); same(await js(`return [place, $("title").textContent]`), ["campaigns/creator", "Campaign creator"], "the creator's first page")
    await to("New campaign"); await enter(); same(await js(`const r = $("cr-submit").getBoundingClientRect(); return [r.width > 100, r.bottom < innerHeight]`), [true, true], `the pinned button at ${w} x ${h}`); await shot(`${w}-new`)
    await esc(); await esc(); await wait(300)
    same(await js(`return place`), "campaigns", "back from the first page leaves the creator")
    same(await js(fits), [true, true, true, []], `the list at ${w} x ${h}`); await shot(`${w}-campaigns`)
    if (w !== 960) { await js(`$("cm-creator").click()`); await wait(200); await settled(); await to("Rookie Road"); await enter() }
  }
  await send("Emulation.clearDeviceMetricsOverride")
  await esc(); same(await js(`return place`), "home", "and from the campaigns, the garage")
  // nothing installed
  await js(`test.campaigns = []; test.last = ""; cm.data = null; go("campaigns")`); await wait(300)
  same(await js(`return [$("cm-rows").textContent.includes("No campaigns yet"), document.activeElement.id]`), [true, "cm-creator"], "no campaigns: the creator is what is offered")
  await shot("campaigns-none")
  same(errors, [], "errors by the end")
} finally {
  try { process.kill(-browser.pid) } catch { browser.kill() } // (Windows has no process groups)
  if (flat) try { execSync(`pkill -f -- --user-data-dir=${home}`) } catch { }
  await wait500()
  await rm(home, { recursive: true, force: true }).catch(() => { })
  server.close()
}
async function wait500() { await new Promise((ok) => setTimeout(ok, 500)) }
console.log(`page: ${checks} checks, ${bad} failed`)
process.exit(bad ? 1 : 0)
