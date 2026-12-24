"use strict"
// The menus' sounds and songs, made from the player's disc while the launcher runs (DiscSound.cs, MenuMusic.cs): the
// pointer's tick, the OK, the way back, and in the corner of the help bar the song that plays.

const audio = { ctx: null, sounds: {}, out: null, music: null, look: null, disc: null, tracks: [], track: -1, source: null, asked: 0 }

function audioOn() {
  if (audio.ctx || !state || state.silent) return audio.ctx
  const Context = window.AudioContext || window.webkitAudioContext
  if (!Context) return null
  const c = audio.ctx = new Context()
  audio.out = c.createGain(); audio.out.connect(c.destination)
  audio.look = c.createAnalyser(); audio.look.fftSize = 64; audio.look.connect(c.destination)
  audio.music = c.createGain(); audio.music.connect(audio.look)
  return c
}
// (a web view may keep sound back until something is pressed)
for (const e of ["pointerdown", "keydown"]) document.addEventListener(e, () => { if (audio.ctx && audio.ctx.state === "suspended") audio.ctx.resume() }, true)

async function decoded(bytes) {
  return new Promise((ok, no) => { const p = audio.ctx.decodeAudioData(bytes, ok, no); if (p && p.then) p.then(ok, no) })
}
// the picked disc's sounds, then its songs; nothing is said when there are none (a .chd can't be read here)
async function loadSounds() {
  if (!state || !state.checks.disc || audio.disc === state.settings.disc || !audioOn()) return
  audio.disc = state.settings.disc
  audio.sounds = {}
  audio.tracks = []
  try {
    for (const [name, text] of Object.entries(await call("sound.menu"))) audio.sounds[name] = await decoded(Uint8Array.from(atob(text), (c) => c.charCodeAt(0)).buffer)
    audio.tracks = await call("music.list")
  } catch { }
  loudness()
  musicRender()
}
// (one sound for one press: a button's OK after what the press itself had to say isn't heard)
const said = { name: "", at: 0 }
function blip(name) {
  const now = performance.now()
  if (now - said.at < 60 && (name === said.name || (name === "ok" && said.name !== "cursor"))) return
  said.name = name; said.at = now
  const s = audio.sounds[name]
  if (!s || !audio.ctx || !state.settings.launcherSounds) return
  const n = audio.ctx.createBufferSource()
  n.buffer = s; n.connect(audio.out); n.start()
}

// ---- the songs, one after the other

const wantsMusic = () => state && state.settings.launcherMusic > 0 && !state.checks.running && audio.tracks.length > 0 && !document.hidden
function loudness() {
  if (!audio.ctx) return
  audio.out.gain.value = (state.settings.launcherSounds / 100) ** 2
  audio.music.gain.setTargetAtTime((state.settings.launcherMusic / 100) ** 2 * .8, audio.ctx.currentTime, .1)
  if (wantsMusic()) { if (audio.track < 0) playSong(0) } else stopSong()
}
async function playSong(n) {
  if (!audioOn() || !audio.tracks.length) return
  n = (n + audio.tracks.length) % audio.tracks.length
  stopSong()
  audio.track = n
  const asked = ++audio.asked
  musicRender()
  try {
    const url = await call("music.song", { track: n })
    const song = await decoded(await (await fetch(url)).arrayBuffer())
    if (asked !== audio.asked || !wantsMusic()) { if (asked === audio.asked) audio.track = -1; return }
    const s = audio.source = audio.ctx.createBufferSource()
    s.buffer = song; s.connect(audio.music); s.start()
    s.onended = () => { if (audio.source === s) playSong(n + 1) }
  } catch { if (asked === audio.asked) audio.track = -1 }
}
function stopSong() {
  audio.asked++
  const s = audio.source
  audio.source = null
  audio.track = -1
  if (s) try { s.stop() } catch { }
}
document.addEventListener("visibilitychange", () => { if (state) loudness() })

const bars = [...document.querySelectorAll("#mus .eq u")], levels = new Uint8Array(32)
setInterval(() => {
  if (!audio.source || document.hidden) return
  audio.look.getByteFrequencyData(levels)
  bars.forEach((b, i) => { b.style.height = .6 + levels[[1, 3, 7, 13][i]] / 255 * 2.8 + "rem" })
}, 120)

function musicRender() {
  const on = audio.tracks.length > 0, set = state.settings, n = Math.max(0, audio.track), song = audio.tracks[n]
  $("mus").hidden = !on
  $("mus").classList.toggle("off", !set.launcherMusic)
  if (on) { $("mus-name").textContent = set.launcherMusic ? song.name : "Music off"; $("mus-artist").textContent = set.launcherMusic ? song.artist : "" }
  $("mus-loud").textContent = set.launcherMusic ? set.launcherMusic + " %" : "Off"
  for (const id of ["song", "mus-song"]) if (document.activeElement !== $(id)) fill($(id), on ? audio.tracks.map((t, i) => ({ value: i, name: t.name })) : [{ value: 0, name: "Needs your disc as an .iso" }], n)
  block($("song"), !on && "The songs are played from your own disc. This needs a Gran Turismo 4 disc image as an .iso.")
  for (const [id, v] of [["mus-vol", set.launcherMusic], ["launcherMusic", set.launcherMusic], ["launcherSounds", set.launcherSounds]]) {
    if (document.activeElement !== $(id)) $(id).value = v
    $(id + "-v").textContent = v ? v + " %" : "Off"
  }
  $("mus-mute").textContent = set.launcherMusic ? "Mute" : "Sound on"
}
let lastMusic = 60
const setMusic = (v) => { if (state.settings.launcherMusic) lastMusic = state.settings.launcherMusic; change({ launcherMusic: v }); loudness() }
$("mus-vol").oninput = $("launcherMusic").oninput = (e) => setMusic(+e.target.value)
$("launcherSounds").oninput = (e) => { change({ launcherSounds: +e.target.value }); loudness(); blip("cursor") }
$("song").onchange = $("mus-song").onchange = (e) => { if (!state.settings.launcherMusic) setMusic(lastMusic); playSong(+e.target.value) }
$("mus-mute").onclick = () => setMusic(state.settings.launcherMusic ? 0 : lastMusic)
$("mus-close").onclick = () => closeLayer()
$("mus").onclick = () => openLayer($("music-box"))
