"use strict"
// Pictures that are drawn once and then only copied. On Linux the page is drawn by the processor (Platform.PageOnTheProcessor),
// and each time the pointer glides over a thing, that thing is drawn again: a controller's drawing took 75 ms, the page's
// chequered ground 30. So every picture is a canvas with exactly the pixels it has on the screen.

const pictures = new Map() // address → its image, loaded once
const pictureOf = (src) => {
  if (!pictures.has(src)) pictures.set(src, new Promise((ok) => { const i = new Image(); i.onload = () => ok(i); i.onerror = () => { pictures.delete(src); ok(null) }; i.src = src }))
  return pictures.get(src)
}
const sized = new ResizeObserver((list) => { for (const { target } of list) target.paint() })
addEventListener("resize", () => { for (const c of document.querySelectorAll("canvas")) if (c.paint) c.paint() }) // (another screen: other pixels in the same size)
const pixels = (c) => { if (/rotate/.test(c.style.transform)) return [Math.round(c.offsetWidth * devicePixelRatio), Math.round(c.offsetHeight * devicePixelRatio)]; const r = c.getBoundingClientRect(), d = devicePixelRatio; return [Math.round(r.right * d) - Math.round(r.left * d), Math.round(r.bottom * d) - Math.round(r.top * d)] }

// a canvas that draws itself whenever its size on the screen changes: draw(context, width, height)
function painted(c, draw) {
  c.paint = (again) => {
    const [w, h] = pixels(c)
    if (w < 1 || h < 1 || (!again && c.width === w && c.height === h && c.drawn)) return
    c.width = w; c.height = h; c.drawn = true
    const x = c.getContext("2d")
    x.imageSmoothingQuality = "high"
    draw(x, w, h)
  }
  c.drawn = false
  sized.observe(c)
  c.paint(true)
  return c
}
// A picture file in one. how: { cover: [x, y] } fills the box and is cut (0 to 1: which part is kept), else all of it shows and
// the box takes its shape; after(context, width, height) draws over it.
function art(c, src, how = {}) {
  if (c.dataset.src === src) return c
  c.dataset.src = src || ""
  c.hidden = !src
  if (!src) return c
  pictureOf(src).then((i) => {
    if (c.dataset.src !== src) return
    if (!i) { c.hidden = true; return }
    const iw = i.naturalWidth || 1, ih = i.naturalHeight || 1
    if (!how.cover) c.style.aspectRatio = `${iw} / ${ih}`
    painted(c, (x, w, h) => {
      const k = how.cover ? Math.max(w / iw, h / ih) : Math.min(w / iw, h / ih), [ax, ay] = how.cover || [.5, .5]
      x.drawImage(i, (w - iw * k) * ax, (h - ih * k) * ay, iw * k, ih * k)
      if (how.after) how.after(x, w, h)
    })
  })
  return c
}
const newArt = (src, cls, how) => { const c = el("canvas", cls); return art(c, src, how) }
const drawing = (svg) => "data:image/svg+xml," + encodeURIComponent(svg.replace("<svg ", '<svg xmlns="http://www.w3.org/2000/svg" '))
const curArt = art(document.getElementById("cur"), drawing(`<svg viewBox="0 0 72 80"><path d="M8 9 64 48 35 51 18 72Z" fill="#000" opacity=".16" stroke="#000" stroke-width="5" stroke-linejoin="round"/><path d="M8 9 64 48 35 51 18 72Z" fill="#000" opacity=".34"/><path d="M4 3 60 42 31 45 14 66Z" fill="#efb51c" stroke="#8a5e04" stroke-width="1.5"/><path d="M4 3 31 45 14 66Z" fill="#fff" opacity=".22"/></svg>`))
curArt.hidden = true
// the canvases written in a page's own text: <canvas data-art="drive/ps.svg">
const artIn = (box) => { for (const c of box.querySelectorAll("canvas[data-art]")) art(c, c.dataset.art) }

// the ground under every page: GT4's fine chequers over a light from below
painted(document.getElementById("ground"), (x, w, h) => {
  const u = parseFloat(getComputedStyle(document.documentElement).fontSize) * devicePixelRatio, s = Math.max(2, Math.round(1.4 * u))
  x.save()
  x.translate(w * .55, h)
  x.scale(1.2 * w, 1.1 * h)
  const g = x.createRadialGradient(0, 0, 0, 0, 0, 1)
  g.addColorStop(0, "#a5a5a9"); g.addColorStop(.45, "#8a898d"); g.addColorStop(.9, "#565557")
  x.fillStyle = g
  x.fillRect(-2, -2, 4, 4)
  x.restore()
  x.fillStyle = "#ffffff0d"
  for (let r = 0; r * s < h; r++) for (let c = r % 2; c * s < w; c += 2) x.fillRect(c * s, r * s, s, s)
})
// Soft shadows and glows are a picture too, stretched round a panel (app.css, --shade and --glow): a third of its width is the
// soft edge on each side, and where the panel itself lies there is nothing.
for (const [name, colour, dx, dy, soft] of [["--shade", "#000000b0", 9, 12, 20], ["--glow", "#ffab20e0", 0, 0, 34]]) {
  const c = document.createElement("canvas"), x = c.getContext("2d")
  c.width = c.height = 120
  x.shadowColor = colour; x.shadowBlur = soft; x.shadowOffsetX = dx + 300; x.shadowOffsetY = dy
  x.fillRect(40 - 300, 40, 40, 40)
  x.clearRect(40, 40, 40, 40)
  document.documentElement.style.setProperty(name, `url(${c.toDataURL()})`)
}
