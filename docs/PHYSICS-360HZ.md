# Car physics at 360 Hz (GT4_PHYS_DIV)

GT4 steps its race once per 60 Hz frame. `GT4_PHYS_DIV=n` runs the car physics in n ticks inside
that frame (6 = 360 Hz) while everything counted in frames stays at 60 Hz. With n = 1 (the
default) the code takes the PS2's path exactly: tools/phys_trace.py `diff` shows it bit-identical to
the build before the change.

## How the race is stepped

- The frame loop (`func_001016E8`) runs the update list once per VBLANK, which reaches
  `RaceBase__updateRace` once a frame.
- `func_0034DB30` (the dynamics conductor's step) is one car-physics step: about 40 passes over the
  cars, then collisions, standings, the lap clock and the rubber band.
- Each car's step is a variable: car+0x54C = spd/60 s and car+0x550 = 60/spd, written by
  `func_003658A0` at the start of each step (spd is the AI rubber band's time scale, 1.0 for most
  cars). Most of the integrators read it: tyres, suspension, engine rpm, body velocity, gravity,
  heat and wear. That is what makes a shorter tick possible.
- What does not scale with it: frame counters (countdowns, the 60-frame flag windows, gear and
  driver state machines, the lap clock's +50 units of 1/3 ms a call), per-call filters
  (`x = (x + y) / 2`, `x *= 0.98`) and a few springs with 1/60 written in.

## The schedule (`src/game/override/race/DynamicsConductor_DynamicsConductorBattle2P/func_0034DB30.cpp`)

**Once per frame, before the ticks** (with the frame's step, spd/60):
- the net filter and request latches (`func_003F1148`, `func_0035BE60`) and the wait gate
- the state snapshot the renderer blends from (`func_00343ED0`; it is also the lap line's
  previous position)
- the driver state machine (`func_00355E10`, `func_0035CA60`) and the start countdown block.

**Every tick** (step spd/(60n)), in the PS2's order:
- engine (`func_00357700`): its two frame-counted calls (`func_0035C0B8`, `func_0035ACB0`) run on
  tick 0 only.
- on tick 0 only, with the frame's step: the control stage `func_00349FD0` (pad or AI latch, events,
  steering extrapolation) and the standing-still counter `func_0035D1D0`. The throttle the control
  stage leaves (sub+0x494) and each wheel's +0x64 factor are put back before each later tick's
  driver aids, because the aids scale them in place. Without the wheel half, the factors compounded
  to a quarter of their 60 Hz size and the cars lost about 40 m in the first lap's opening minute.
- steering actuators, wheel slip, driver aids (`func_003F79A0`), drivetrain (`func_003535B0`),
  tyre wear and heat.
- on tick 0 only: the impact latch reset `func_00350308` and the `info.timer` 60-frame window.
- collisions (vcall 0x68).
- on the last tick only: the car-vs-car awareness table `func_003F4638`.
- slipstream and assist ramps, wheel geometry, road probes, surface grip (`func_00369888`: its
  edge counter and the conductor's surface report on the last tick), the continuous half of the
  main dynamics `func_00344530`, and tyre heat and wear.

**Once per frame, after the ticks** (the frame's step again):
- the per-call half of `func_00344530` (impact and feedback records, timers, decays, the 0.45/0.30
  smoothing)
- pit and limit flags, the wheel spring with 1/60 written in, course position, line crossings and
  the lap clock (vcall 0x78, still +50 a frame), standings, the rubber band, force feedback, the
  motion output, crew animation, the type-3 pulse, and the sound timers.

## Nested fixes (each is a no-op at n = 1)

| Function | Change |
|---|---|
| `func_003658A0` | step spd/(60n), rate 60n/spd |
| `func_00357700` | `func_0035C0B8`, `func_0035ACB0` on tick 0 |
| `func_00344530` | split into a per-tick half and a per-frame half (`gt4port_phys_half`) |
| `func_003F9D00` | the traction control spring's 1/60 becomes a tick |
| `func_0035FC68` | the aid hold counter counts down on tick 0 only |
| `func_00350D40`, `func_0035DC08` | the springs' 1/60 becomes a tick |
| `func_003535B0` | gear choice (`func_00351DC8`, `func_00351EB0`) on the last tick |
| `func_00354CE8` | the 30-frame sampler on tick 0 |
| `func_00354B78` | its hold counter counts on tick 0 |
| `func_003554A0` | turbo levels carry the fraction the 16-bit truncation drops; f508's halving per call becomes 1-0.5^(1/n) per tick |
| `func_0045BB60` | the impact record `func_0045CC60` gets the frame's summed impact once, on the last tick |
| `func_00369888` | edge counter and surface report on the last tick |

## Still at 60 Hz, on purpose

The course, effects, camera, sound, HUD, replay recording (one input packet a frame, used by all n
ticks), network races (n is forced to 1) and the solitary step `func_003F58B0` makes.

## Open

- `func_003F4C18`'s push block (the car-on-car shove) still runs every tick.
- Recordings made at one n replay with drift at another (they are inputs re-simulated). Demos and
  shipped ghosts were made at 60 Hz.
- `func_003F71C8` (crew animation) and other once-a-frame passes see the frame's step, as on the PS2.
- Readers not yet found: `sub+0x5FA/0x5FB`, wheel `+0x90`, `+0xC0/0xC4`, car `+0x780/0x784`.
- Rendering still blends the last 60 Hz frame (the snapshot is taken once a frame). Drawing between
  ticks is the next phase.

## Where it stands (2026-11-27)

The same autodrive race (Arcade, Nordschleife, 6 cars) at 60 Hz and at 360 Hz:
- through the rolling start and the first 50 s, every car is within 2 m of its 60 Hz position (with
  the same lap clock, frame for frame)
- after that the pack diverges: cars end up 10 to 150 m apart by 250 s, both ahead and behind.
  Some of that is the chaos of six cars racing (one 360 Hz car spun where the 60 Hz one did not);
  some may still be per-call logic.
- the 6 ticks cost about 0.39 ms a frame on the game thread (0.9 ms at worst).

Fields that differ most between the two runs (fielddiff over 25-60 s): wheel +0x70/+0x7C and
sub+0x66C run at about 1/6 (amounts per step, harmless unless a once-a-frame pass reads them as
per-frame), and four floats at car+0xA8C..0xA98 run 3-5 times larger (not yet traced).

## Measuring

- `GT4_PHYS_TRACE=path` (plus `GT4_PHYS_TRACE_FRAMES`) writes every frame's car blocks and the
  conductor's clock. Readers: `py -3 -P tools/phys_trace.py info|diff|drift`.
- `tools/phys_run.ps1 -Out dir [-Env "set GT4_PHYS_DIV=6&& "]` is one hidden autodrive race (Arcade,
  `--race`, `GT4_AUTODRIVE`) with a trace. Races are deterministic run to run, so `diff` of two n = 1
  runs is "identical", ignoring heap pointers.
- With either variable set, gt4.log gets `physics: step mean/max us` every 600 frames.
