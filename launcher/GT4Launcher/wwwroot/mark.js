// The header's GT4 save icon, turning: the real model (icon_model.js, from tools/ps2icon_export.py) drawn with
// WebGL every display frame, so it turns smoothly at any refresh rate. Shading as tools/ps2icon_render.py (which
// drew icon.png). Without WebGL or the model the <img> stays; with reduced motion it is drawn once, standing still.
(function () {
  const img = document.querySelector(".brand .mark")
  const model = window.GT4_ICON
  if (!img || !model) return

  const SECONDS_PER_TURN = 7
  const PITCH = 22 * Math.PI / 180 // tilted towards the viewer to show the top face, as icon.png
  const STILL_YAW = -35 * Math.PI / 180

  const canvas = document.createElement("canvas")
  canvas.className = "mark"
  canvas.setAttribute("aria-hidden", "true")
  const gl = canvas.getContext("webgl", { alpha: true, premultipliedAlpha: true, antialias: true })
  if (!gl) return

  const vs = `
    attribute vec3 aPos; attribute vec3 aNrm; attribute vec2 aUv;
    uniform mat3 uRot; uniform vec3 uCentre; uniform float uScale;
    varying vec2 vUv; varying float vShade;
    void main() {
      vec3 p = uRot * (aPos - uCentre) * uScale;
      vec3 n = uRot * aNrm;
      // as ps2icon_render.py: light (-0.4, -0.6, -0.7) normalised, shade 0.55 + 0.45 * max(-n.l, 0)
      vShade = 0.55 + 0.45 * clamp(-dot(n, normalize(vec3(-0.4, -0.6, -0.7))), 0.0, 1.0);
      vUv = aUv;
      // icon space: y grows downwards, smaller z is nearer
      gl_Position = vec4(p.x, -p.y, p.z * 0.5, 1.0);
    }`
  const fs = `
    precision mediump float;
    uniform sampler2D uTex;
    varying vec2 vUv; varying float vShade;
    void main() {
      // vertex colour 128 is 1.0 on the PS2 (white = 255/128); the 1.15 matches icon.png's brightness
      vec3 c = texture2D(uTex, fract(vUv)).rgb * (255.0 / 128.0) * vShade * 1.15;
      gl_FragColor = vec4(min(c, 1.0), 1.0);
    }`
  function shader(type, src) {
    const s = gl.createShader(type)
    gl.shaderSource(s, src); gl.compileShader(s)
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s))
    return s
  }
  let prog
  try {
    prog = gl.createProgram()
    gl.attachShader(prog, shader(gl.VERTEX_SHADER, vs)); gl.attachShader(prog, shader(gl.FRAGMENT_SHADER, fs))
    gl.linkProgram(prog)
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog))
  } catch (e) { console.warn("mark:", e); return }
  gl.useProgram(prog)

  function attrib(name, data, n) {
    const b = gl.createBuffer()
    gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.STATIC_DRAW)
    const at = gl.getAttribLocation(prog, name)
    gl.enableVertexAttribArray(at); gl.vertexAttribPointer(at, n, gl.FLOAT, false, 0, 0)
  }
  attrib("aPos", model.pos, 3); attrib("aNrm", model.nrm, 3); attrib("aUv", model.uv, 2)
  const count = model.pos.length / 3

  // one centre and scale for every angle (the bounding sphere), so the cube doesn't grow and shrink as it turns
  const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity]
  for (let i = 0; i < model.pos.length; i++) { lo[i % 3] = Math.min(lo[i % 3], model.pos[i]); hi[i % 3] = Math.max(hi[i % 3], model.pos[i]) }
  const centre = lo.map((l, i) => (l + hi[i]) / 2)
  let radius = 0
  for (let i = 0; i < model.pos.length; i += 3)
    radius = Math.max(radius, Math.hypot(model.pos[i] - centre[0], model.pos[i + 1] - centre[1], model.pos[i + 2] - centre[2]))
  gl.uniform3fv(gl.getUniformLocation(prog, "uCentre"), centre)
  gl.uniform1f(gl.getUniformLocation(prog, "uScale"), 0.98 / radius)
  const uRot = gl.getUniformLocation(prog, "uRot")

  gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS)
  gl.clearColor(0, 0, 0, 0)

  let ready = false
  const tex = gl.createTexture()
  const image = new Image()
  image.onload = () => {
    gl.bindTexture(gl.TEXTURE_2D, tex)
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image)
    gl.generateMipmap(gl.TEXTURE_2D) // 128 x 128: drawn at about 42 px, so mipmaps keep the logos clean
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR)
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR)
    ready = true
    img.replaceWith(canvas)
    resize()
    if (still.matches) draw(STILL_YAW); else requestAnimationFrame(frame)
  }
  image.src = model.tex

  function resize() {
    const r = canvas.getBoundingClientRect(), dpr = window.devicePixelRatio || 1
    const w = Math.max(1, Math.round(r.width * dpr)), h = Math.max(1, Math.round(r.height * dpr))
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h }
    gl.viewport(0, 0, canvas.width, canvas.height)
  }

  // turntable: turn about the cube's own vertical axis, then tilt towards the viewer
  function draw(yaw) {
    const cy = Math.cos(yaw), sy = Math.sin(yaw), cp = Math.cos(PITCH), sp = Math.sin(PITCH)
    // Rx(pitch) * Ry(yaw), column-major for WebGL
    gl.uniformMatrix3fv(uRot, false, [
      cy, sp * sy, -cp * sy,
      0, cp, sp,
      sy, -sp * cy, cp * cy,
    ])
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT)
    gl.drawArrays(gl.TRIANGLES, 0, count)
  }

  // the angle follows the clock, not the frame count: the same speed at 60, 144 or 240 Hz
  let start = 0
  function frame(t) {
    if (!ready || still.matches) return
    if (!start) start = t
    draw(STILL_YAW + ((t - start) / 1000 / SECONDS_PER_TURN) * 2 * Math.PI)
    requestAnimationFrame(frame)
  }

  const still = matchMedia("(prefers-reduced-motion: reduce)")
  still.addEventListener("change", () => { if (still.matches) draw(STILL_YAW); else { start = 0; requestAnimationFrame(frame) } })
  window.addEventListener("resize", () => { if (ready) { resize(); if (still.matches) draw(STILL_YAW) } })
})()
