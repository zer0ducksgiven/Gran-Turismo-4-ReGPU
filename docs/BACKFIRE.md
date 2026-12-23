# Exhaust flames (Z-tune: "New exhaust flames", feature `backfires`)

GT4 shows one small flame model for 0.1 to 0.2 s at each exhaust pipe. With the feature on, each backfire is a burst of its
own, of a kind that suits the car. When a car backfires is GT4's own plus the times below. Off: GT4's flame.

| Kind (`GT4_BACKFIRE_KIND`) | Cars | Look |
|---|---|---|
| 1 pop | road cars without a turbo | one or two tiny blue-white pops |
| 2 crackle | sporty ones | 3 to 6 quick orange pops from pipe to pipe, some sparks |
| 3 fireball | turbo road cars | 1 to 3 quick orange balls, the first the largest |
| 4 spear | big engines (V8, V10, V12) | 1 to 3 short jets, orange, lilac or blue |
| 5 anti-lag | rally cars, small turbo race cars | 3 to 6 fast bangs, blue-white and orange |
| 6 rotary | rotaries | 1 to 3 larger yellow-white flashes, dark between them |
| 7 flash | big turbo race cars | 2 to 4 cracks, a stronger one first, some blue, sparks |
| 8 blue | race cars without a turbo | 1 to 3 short blue or lilac jets |
| 9 six | turbo sixes (Skylines, Supras) | 1 or 2 single hits: a fat white burst or a thin pink tongue, at times an orange lick |

All but the rotaries' keep to the crackle's size, and all to its brightness and time: single flashes last 0.05 to 0.12 s and none is held.

About one in four is of a kind near the car's own; sizes, lengths and pipes vary each time, and each car has its own size and
leaning to a colour. A road car never gets the flash. Fire gets at most 0.5 m from the
pipe on a road car and 0.9 m on a race car, at any speed. The flames light the road (GT4's own second pass) and drift back in the air as the car drives on.

- `src/game/runtime/backfire.c`: the bursts and the drawing. Their random numbers are their own: races and replays are not
  touched.
- `src/hal/backfire.cpp`: which kind a car gets, and the pictures, made at the first race.
- `src/game/override/race/unit_003D5FC0/func_003D6D30.cpp` (when) and
  `src/game/override/engine/unit_00450248/func_00452AC8.cpp` (where) call them.
- With Rygar Edition's night or weather over the picture the flames are drawn after it, and light the road as its lamps do
  (`gt4_backfire_light`, `src/game/runtime/rygar_scene.c`).
- Quads on the ground must face up: GT4's drawing culls the other side.

Tests: `GT4_BACKFIRE_EVERY=ms` makes every car backfire that often (GT4's own flame too, with the feature off), `GT4_BACKFIRE_KIND=1..9` forces a
kind, 10 shows each in turn, `GT4_CAMERA_ON=n` starts a race on the n-th camera of cameras.ini.

## When

GT4 backfires only on a gear change at full throttle, and only above a power limit. With the feature on, `react()` in
`src/game/runtime/backfire.c` adds: changes down, lifting off at high revs, pops while the car slows on the engine (no
sound), revving at a standstill (blips and held revs), and light ones on changes up for cars too weak for GT4's own. How often
goes by the engine's power, 0 at 90 PS to 1 at 500 (a little more for a turbo or a race car); the power is caught in
`func_003F3278`. A car with no engine parts
fitted does so 0.7 times as often as a tuned one (`GT4_BACKFIRE_TUNED=1`: all as tuned). Weaker engines make more of the small faint
licks (90% of theirs, 30% of the strongest's). Blue is the rarer colour on every car: `fire()` picks it hit by hit at the end. `GT4_BACKFIRE_LOG=1` logs each with its reason (why: 1 down, 2 lift, 3 slowing,
4 standing blip, 5 standing held, 6 light change up).

Only some of these happen, GT4's own among them, by size (`let()`): six in ten of the small licks, four in ten of the pops,
crackles, spears and blue jets, a quarter of the big loud kinds. One left out has no flame and no sound.

## The sound (feature `backfire_sounds`)

GT4 has two bangs (effects 49 and 68) for every car, one a backfire, at one pitch and level. With the feature on, `fire()` notes
each flash and `gt4_backfire_play()` plays a bang as it shows, with the level and side GT4 works out for the exhaust
(`func_00392640`). `src/hal/backfire_sound.cpp` makes the sounds at the first race, ten takes for each of the ten kinds; nothing
is recorded or shipped. Each has an echo off
the surroundings (five returns over a long dark roll, all round in stereo), more of it and longer the bigger the kind and the
flash. Their bands and times follow measurements of real rotary and turbo-six backfires. They are mixed in
`spu2.cpp` with the game's effects, so its volume and reverb apply. Needs `backfires`; with that off the sound is GT4's.

`GT4_BACKFIRE_SOUND=0..2` (and the F8 panel's button): GT4's, GT4's two for each flash, the new ones.
`GT4_BACKFIRE_WAV=file` writes every take (48 kHz, 16-bit, mono, raw).
