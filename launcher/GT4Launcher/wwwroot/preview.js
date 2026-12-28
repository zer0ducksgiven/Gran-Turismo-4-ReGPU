"use strict"
// The picture beside the graphics options: one moment of a race as the settings, all of them together, draw it.
// tools/launcher_preview.py had the game draw that moment with each setting changed; here the differences are added up again
// (preview/*.webp; a texture pack is an example), the picture is taken down to the resolution chosen, and the tone mapping is the game's own formula
// (src/host/tonemap.cpp). It is worked out a few milliseconds at a time: whatever moves on the page goes on moving.

const SHEET = { near: [540, 304], whole: [720, 397] } // the size of one picture in them; near is 1:1 of a 1920 pixel wide race
const SLOTS = { open: 0, lit: 1, coat: 2, rays: 3, pack: 4, original: 5, ultra: 6 } // the differences, after the plain pictures (near 4, whole 2) and the older renderer's
const FRAME = [1920, 1058], GAUGE_AT = [540, 247, 180, 150]
const preview = { sheets: new Map(), key: "", want: null, busy: false, made: 0 }
const breath = () => new Promise((ok) => setTimeout(ok))
let sliceEnd = 0
const slice = async () => { if (performance.now() > sliceEnd) { await breath(); sliceEnd = performance.now() + 5 } }
const board = (w, h) => { const c = document.createElement("canvas"); c.width = w; c.height = h; return c }

// one of a sheet's pictures as numbers, read when it is first wanted
async function pictureAt(name, n) {
  const kind = name.split("_")[0], [w, h] = SHEET[kind], key = `${name} ${n}`
  if (!preview.sheets.has(key)) {
    const i = await pictureOf(`preview/${name}.webp`)
    if (!i) return null
    const x = board(w, h).getContext("2d", { willReadFrequently: true })
    x.drawImage(i, 0, -n * h)
    preview.sheets.set(key, x.getImageData(0, 0, w, h).data)
    await slice()
  }
  return preview.sheets.get(key)
}

// what of the settings the picture can show, in its own terms
const GROUND = ["texturePacks", "oldRenderer"] // (seen best on the ground beside the road)
const VIBRANCE = .3 // (src/host/settings.h)
const DIALS = ["original", "arc", "sweep", "heritage", "ring"]
function previewOf(s, row, dial) {
  const old = s.oldRenderer, lit = s.ssLighting && !old, [rw, rh] = String(s.resolution).split("x").map(Number)
  const height = s.fullscreen ? screen.height * devicePixelRatio : rh || 1080, k = s.renderScale
  const own = Math.min(1, height / 1080)
  let across = k ? 640 * k / 1920 : own, down = k ? 448 * k / 1080 : own
  const over = k && 448 * k > height * 1.4 // (drawn finer than the window: its edges come out as smooth as MSAA's)
  if (!s.clarity) { across = Math.min(across, 1 / 3); down = Math.min(down, 448 / 1080) } // (the full-screen effects pass the picture through the PS2's size)
  return {
    view: s.chaseCamera && row === "chaseCamera" ? "u" : s.gt3Camera ? "g" : "c", close: !CLOSE.includes(row) ? "" : row === "raceGauge" ? "d" : row === "sharpUi" ? "h" : GROUND.includes(row) ? "t" : "view", old,
    pack: row === "texturePacks" && s.texturePacks, // (what a player's own pack draws isn't known here: an example, beside this option only)
    smooth: s.msaa > 1 && !old || over, sharp: s.sharpTextures, model: s.carDetail,
    lit: lit ? (s.ssLightingStrength / 1.5) ** .83 : 0, contact: s.ssShadows, rays: lit && s.rtShadows, coat: lit ? s.paintCoat ** .64 : 0, // (the powers: as measured between the captures)
    across: Math.min(1, across), down: Math.min(1, down), window: own, blocks: !s.clarity && k > 0 && k < 3, deflicker: s.deflicker, narrow: s.aspect === "4:3",
    drawn: s.sharpUi, gauge: Math.max(0, DIALS.indexOf(dial || s.raceGauge)), tone: s.tonemap ? VIBRANCE : -1,
  }
}

// ---- GT7's tone mapping, SDR (tonemap.cpp, Mapped): a table of 21³ colours, and between them a straight line

const TONE = 21
const tone = { of: -1, table: null }
const PQ = { N: 2610 / 16384, M: 2523 / 32, C1: 3424 / 4096, C2: 2413 / 128, C3: 2392 / 128 }
const pq = (v) => { const g = (Math.max(v, 0) / 1e4) ** PQ.N; return ((PQ.C1 + PQ.C2 * g) / (1 + PQ.C3 * g)) ** PQ.M }
const unpq = (v) => { const g = Math.min(1, Math.max(0, v)) ** (1 / PQ.M); return (Math.max(g - PQ.C1, 0) / (PQ.C2 - PQ.C3 * g)) ** (1 / PQ.N) * 1e4 }
const step01 = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t) }
function toIctcp(r, g, b) {
  const l = pq((1688 * r + 2146 * g + 262 * b) / 4096), m = pq((683 * r + 2951 * g + 462 * b) / 4096), s = pq((99 * r + 309 * g + 3688 * b) / 4096)
  return [(l + m) / 2, (6610 * l - 13613 * m + 7003 * s) / 4096, (17933 * l - 17390 * m - 543 * s) / 4096]
}
const PEAK = 2.5, LINE = .444, BEND = (LINE - 1) / (.25 - 1), KA = PEAK * LINE + PEAK * BEND, KB = -PEAK * BEND * Math.exp(LINE / BEND), KC = -1 / (BEND * PEAK)
const HIGHLIGHTS = Math.min(1, Math.max(0, Math.log((PEAK - KA) / KB) / KC / 2.5 - 1)), TARGET = pq(PEAK * 100)
const curve = (x) => { if (x < 0) return 0; if (x >= LINE * PEAK) return KA + KB * Math.exp(x * KC); const w = step01(0, .538, x); return (1 - w) * .538 * (x / .538) ** 1.28 + w * x }
function toned(r, g, b, vibrance) {
  const hi = Math.max(r, g, b), lo = Math.min(r, g, b), sat = hi > .0001 ? (hi - lo) / hi : 0
  let c = [r, g, b].map((v) => v <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4)
  const y = .2126 * c[0] + .7152 * c[1] + .0722 * c[2], more = 1 + vibrance * (1 - sat) ** 2 * 1.5
  c = c.map((v) => Math.max(y + (v - y) * more, 0))
  const t = Math.min(1, Math.max(0, (y - .55) / .45)), e = 2.5 * (1 + HIGHLIGHTS * t * t)
  const s = [(.627404 * c[0] + .329283 * c[1] + .043313 * c[2]) * e, (.069097 * c[0] + .91954 * c[1] + .011362 * c[2]) * e, (.016391 * c[0] + .088013 * c[1] + .895595 * c[2]) * e]
  const u = toIctcp(...s.map((v) => v * 100)), k = s.map(curve), ku = toIctcp(...k.map((v) => v * 100))
  const fade = 1 - step01(.98, 1.16, u[0] / TARGET), ct = u[1] * fade, cp = u[2] * fade
  const l = unpq(ku[0] + .00860904 * ct + .11103 * cp), m = unpq(ku[0] - .00860904 * ct - .11103 * cp), n = unpq(ku[0] + .560031 * ct - .320627 * cp)
  const f = [3.43661 * l - 2.50645 * m + .0698454 * n, -.79133 * l + 1.9836 * m - .192271 * n, -.0259499 * l - .0989137 * m + 1.12486 * n]
  const o = k.map((v, i) => .4 * Math.min(.4 * v + .6 * Math.max(f[i], 0) / 100, PEAK))
  return [1.660491 * o[0] - .587641 * o[1] - .07285 * o[2], -.12455 * o[0] + 1.1329 * o[1] - .008349 * o[2], -.018151 * o[0] - .100579 * o[1] + 1.11873 * o[2]]
    .map((v) => { v = Math.min(1, Math.max(0, v)); return 255 * (v <= .0031308 ? v * 12.92 : 1.055 * v ** (1 / 2.4) - .055) })
}
async function toneTable(vibrance) {
  if (tone.of === vibrance) return tone.table
  const n = TONE, t = new Float32Array(n * n * n * 3)
  let at = 0
  for (let r = 0; r < n; r++) for (let g = 0; g < n; g++) { for (let b = 0; b < n; b++) { t.set(toned(r / (n - 1), g / (n - 1), b / (n - 1), vibrance), at); at += 3 } await slice() }
  tone.of = vibrance
  return tone.table = t
}
async function toneAll(d, w, h, t) {
  const n = TONE, R = n * n * 3, G = n * 3, k = (n - 1) / 255
  for (let y = 0; y < h; y++) {
    for (let i = y * w * 4, end = i + w * 4; i < end; i += 4) {
      const r = d[i] * k, g = d[i + 1] * k, b = d[i + 2] * k, r0 = r >= n - 1 ? n - 2 : r | 0, g0 = g >= n - 1 ? n - 2 : g | 0, b0 = b >= n - 1 ? n - 2 : b | 0
      const fr = r - r0, fg = g - g0, fb = b - b0, p = r0 * R + g0 * G + b0 * 3
      const a = (1 - fr) * (1 - fg), c = (1 - fr) * fg, e = fr * (1 - fg), f = fr * fg
      for (let q = 0; q < 3; q++) {
        const o = p + q
        d[i + q] = (1 - fb) * (a * t[o] + c * t[o + G] + e * t[o + R] + f * t[o + R + G]) + fb * (a * t[o + 3] + c * t[o + G + 3] + e * t[o + R + 3] + f * t[o + R + G + 3])
      }
    }
    if (!(y & 7)) await slice()
  }
}

// ---- the picture

async function compose(kind, p) {
  const [w, h] = SHEET[kind], near = kind === "near", sheet = `${kind}_${near && p.close !== "view" ? p.close : p.view}`, first = near ? 5 : 3
  const base = await pictureAt(sheet, p.old && !p.pack ? first - 1 : (near && p.smooth ? 2 : 0) + (p.sharp || p.pack ? 1 : 0))
  if (!base) return null
  const add = []
  const layer = async (name, k) => { const d = k && await pictureAt(sheet, first + SLOTS[name]); if (d) add.push([d, Float32Array.from({ length: 256 }, (_, v) => (v - 128) * 2 * k)]) }
  await layer(p.contact ? "lit" : "open", p.lit)
  await layer("coat", p.coat)
  await layer("rays", p.rays ? 1 : 0)
  await layer("pack", p.pack ? 1 : 0)
  if (near && p.model !== "high") await layer(p.model === "original" ? "original" : "ultra", 1) // (max and auto: this near they are as ultra)
  let c = board(w, h), x = c.getContext("2d", { willReadFrequently: true })
  const picture = x.createImageData(w, h), out = picture.data
  out.set(base)
  for (const [d, t] of add) for (let y = 0; y < h; y++) {
    // (rounded and kept between 0 and 255 by the array itself, a layer at a time)
    for (let i = y * w * 4, end = i + w * 4; i < end; i += 4) { if (d[i] !== 128) out[i] += t[d[i]]; if (d[i + 1] !== 128) out[i + 1] += t[d[i + 1]]; if (d[i + 2] !== 128) out[i + 2] += t[d[i + 2]] }
    if (!(y & 15)) await slice()
  }
  x.putImageData(picture, 0, 0)
  if (!p.drawn) await display(x, kind, p)
  // down to the pixels it is drawn with, then up to the window's, then to the size here
  const fine = near ? 1 : w / FRAME[0], cw = Math.max(1, Math.round(w * Math.min(1, p.across / fine))), ch = Math.max(1, Math.round(h * Math.min(1, p.down / fine)))
  const to = (cw, ch, smooth) => { const n = board(cw, ch), nx = n.getContext("2d", { willReadFrequently: true }); nx.imageSmoothingEnabled = smooth; nx.imageSmoothingQuality = "high"; nx.drawImage(c, 0, 0, cw, ch); c = n; x = nx }
  if (cw < w || ch < h) to(cw, ch, false)
  if (p.deflicker) { x.globalAlpha = .5; x.imageSmoothingEnabled = true; x.drawImage(c, 0, FRAME[1] / 448 * fine * c.height / h); x.globalAlpha = 1 } // (each PS2 line with the one above it)
  const win = Math.min(1, p.window / fine)
  if (win < 1) to(Math.round(w * win), Math.round(h * win), !p.blocks)
  if (c.width !== w || c.height !== h) to(w, h, !p.blocks || win < 1)
  await slice()
  if (p.drawn) await display(x, kind, p)
  if (p.tone >= 0) {
    const t = await toneTable(p.tone), d = x.getImageData(0, 0, w, h)
    await toneAll(d.data, w, h, t)
    x.putImageData(d, 0, 0)
  }
  if (!near && p.narrow) { const bar = Math.round(w / 8); x.fillStyle = "#000"; x.fillRect(0, 0, bar, h); x.fillRect(w - bar, 0, bar, h) }
  return c
}
// the race display over it. In 4:3 its left and right parts move in with the picture's edges.
async function display(x, kind, p) {
  const [w, h] = SHEET[kind], row = p.drawn ? 1 : 0
  if (kind === "near") {
    const [name, n] = p.close === "h" ? ["corner", row] : p.close === "d" ? ["dials", row * DIALS.length + p.gauge] : [], i = name && await pictureOf(`preview/${name}.webp`)
    if (i) x.drawImage(i, 0, n * h, w, h, 0, 0, w, h)
    return
  }
  const i = await pictureOf("preview/hud.webp")
  if (!i) return
  const [gx, gy, gw, gh] = GAUGE_AT, a = Math.round(w * .36), b = Math.round(w * .7), move = p.narrow ? Math.round(w * .101) : 0
  for (const [l, r, by] of [[0, a, move], [a, b, 0], [b, w, -move]]) x.drawImage(i, l, row * h, r - l, h, l + by, 0, r - l, h)
  x.drawImage(i, p.gauge * gw, h * 2 + row * gh, gw, gh, gx - move, gy, gw, gh)
}

// (its box may be less high than the picture: the middle of it then, or the race display's upper part)
const previewDraw = (v) => (x, w, h) => { const c = v.made, k = Math.max(w / c.width, h / c.height); x.drawImage(c, (w - c.width * k) / 2, (h - c.height * k) * v.high, c.width * k, c.height * k) }
async function previewShow(row, dial) {
  const p = previewOf(state.settings, row, dial), key = JSON.stringify(p)
  if (key === preview.key) return
  preview.key = key
  preview.want = p
  if (preview.busy) return
  preview.busy = true
  while (preview.want) {
    const now = preview.want
    preview.want = null
    sliceEnd = performance.now() + 5
    for (const kind of now.close ? ["whole", "near"] : ["whole"]) {
      const c = await compose(kind, now)
      if (c) { const v = $("pv-" + kind); v.made = c; v.high = kind === "near" && now.close === "h" ? .2 : .5; v.paint ? v.paint(true) : painted(v, previewDraw(v)) }
      await breath()
    }
    preview.made++
  }
  preview.busy = false
}
// what a still picture can't show, in words
function previewWords(s, row) {
  const k = s.renderScale
  if (row === "texturePacks") return s.texturePacks ? "On: an example of what a pack can change" : "Off: the game's own textures"
  if (row === "oldRenderer") return s.oldRenderer ? "On: the older renderer's picture" : "Off: the new renderer's picture"
  return [s.fullscreen ? "Fullscreen" : res(s.resolution), k ? `drawn at ${640 * k} × ${448 * k}` : "", s.maxFps ? `${s.maxFps} fps` : "no fps limit"].filter(Boolean).join(" · ")
}
