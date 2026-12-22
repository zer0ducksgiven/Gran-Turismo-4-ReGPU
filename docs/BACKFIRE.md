# Exhaust flames (Z-tune: "New exhaust flames", feature `backfires`)

GT4 shows one small flame model for 0.1 to 0.2 s at each exhaust pipe. With the feature on, each backfire is a burst of its
own, of a kind that suits the car. When a car backfires, how often, and the sound are GT4's own, unchanged. Off: GT4's flame.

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
- Quads on the ground must face up: GT4's drawing culls the other side.

Tests: `GT4_BACKFIRE_EVERY=ms` makes every car backfire that often (GT4's own flame too, with the feature off), `GT4_BACKFIRE_KIND=1..9` forces a
kind, 10 shows each in turn, `GT4_CAMERA_ON=n` starts a race on the n-th camera of cameras.ini.
