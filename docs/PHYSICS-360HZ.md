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
| `func_003F4C18` | the shove (the camera's bump on contact) is judged on the frame's summed move, on the last tick |
| `func_0040CC58` | the cockpit steering wheel's spring: its 1/60 becomes a tick |
| `func_00369DE8` | the wheel leaves the ground on the PS2's test, a 60 Hz step on from its state a frame ago (see below) |

## Still at 60 Hz, on purpose

The course, effects, camera, sound, HUD, replay recording (one input packet a frame, used by all n
ticks), network races (n is forced to 1) and the solitary step `func_003F58B0` makes.

## Spec II

The Spec II build runs the same schedule on the beta's twins: docs/SPEC-II-STAGE2.md section 15.

## Open

- Replays play at the rate they were recorded at (they are inputs re-simulated, so another n
  drifts). A live race notes its n in `gt4port_replay_div`; playback (RaceBase run mode >= 2) steps
  at it. The instant replay re-runs the race with it; loaded replays and demos take it from a tag at
  header +0xC8 ("GT4PCHZ", n, n ^ 0x5A17C0DE) that the replay savers write only when n > 1, else
  60 Hz (PS2 replays, demos). `RaceBase__setRunMode` clears what the ticks carry outside the cars
  (wheel history, gear-level carry) so a replay starts from its race's state. Checked: a 360 Hz
  Tsukuba race and its instant replay match bit for bit; the title demo at 360 Hz matches 60 Hz.
- Ghosts are still stepped once a frame (the solitary step), and their loaders ignore the tag, so a
  ghost saved from a race above 60 Hz will drift. Shipped ghosts were made at 60 Hz.
- Rygar Edition's real gearboxes step the engine and the clutch by themselves, in half milliseconds ([GEARBOX.md](GEARBOX.md)).
- `func_003F71C8` (crew animation) and other once-a-frame passes see the frame's step, as on the PS2.
- Readers not yet found: `sub+0x5FA/0x5FB`, wheel `+0x90`, `+0xC0/0xC4`, car `+0x780/0x784`.
- Rendering still blends the last 60 Hz frame (the snapshot is taken once a frame). Drawing between
  ticks is the next phase.

## Where it stands (2026-11-27)

The same autodrive race (Arcade, Nordschleife, 6 cars, 250 s) at 60 Hz and at 360 Hz:
- through the rolling start and the first 50 s every car stays within 2 m of its 60 Hz position,
  with the same lap clock frame for frame
- the race is chaotic: scaling one car's velocity by 1 + 1e-6 at n = 1 (`GT4_PHYS_KICK`) moves cars
  up to 100 m apart by 250 s, but the pack's mean progress stays the same (+11 m and 0 m in two runs)
- at n = 6 the pack's mean progress is about 90 m short at 250 s (-91 and -90 m in two runs with
  different nudges), about 1.3 % of pace. The leader, in clean air, matches the 60 Hz run in every
  run (0 to +12 m), and so does full-throttle acceleration, so engine and drag agree. The time goes
  in a few places where following cars run wide onto grass and sand: off-track wheel samples rise by
  about half, with surface 3 at 56 to 98 against 0 to 8.
- the one-frame probe agrees from an n = 6 state: stepping it at 1 or at 6 gives the same
  cornering to within 0.07 of 6.3 m/s/s. From an n = 1 state the first n = 6 frame corners about 28 %
  less, which is the switch itself (state built at one step size), not a lasting bias.
- an audit of every race function with 1/60 or 60 written in found none on the per-tick path that
  moves the car. They are camera, HUD, photo, setup, sound or rpm readouts.
- the 6 ticks cost about 0.31 to 0.39 ms a frame on the game thread (0.9 ms at worst).

### The follower loss, found and fixed

- The loss was one car: car 3 ran off at course 3800 m (about 147 s) in 4 of 5 runs at n = 6 and
  none at n = 1, about 200 m each time. Once it braked, it drifted sideways off the 60 Hz line
  (0.3 m by 3725 m, 2-3 m by 3795 m, always the same way) with no other car near.
- The one-frame probe from the same state showed no bias, even under braking. The difference was
  in the state: summed wheel load (+0x9C) was 0.5 % higher at n = 6, 1.5 % at 12 and 6 % at 16
  (the cap is 16). It grew faster than n, so it was not convergence.
- The cause was in `func_00369DE8`, the wheel's ground contact. The wheel counts as in the air
  when its predicted position after the step (state + velocity·dt + ½·accel·dt²) falls short of
  where the road puts it. That margin is about 12 mm at 60 Hz and 0.05 mm at 960 Hz, so the
  course mesh's slope breaks and the rounding of the compression (a difference of two heights near
  150 m) lifted wheels for single ticks. Unloaded wheel samples were 0.5 % at n = 1, 2.2 % at 6 and
  8 % at 16, and they cost grip in bumpy braking zones.
- The fix: at n > 1 the test is the PS2's own, a 60 Hz step on from the wheel's state a frame ago,
  checked against the road now. The integration is still per tick. Unloaded samples are then
  0.52 % at 6 and 0.53 % at 16, the load matches n = 1, and n = 1 stays bit-identical.
- Tried first and dropped: taking the damper velocity over a frame of ticks. It removed the
  0.015 m/s rounding steps but made the load error worse (lag in the damper).
- After the fix, five n = 6 races with different nudges: pack mean +5.6, -23.8, -38.9, +14.4 and
  +121 m at 250 s (mean +15.7) against n = 1's 0, +0.2, +15.7, +18.2 and -12.4 (mean +4.3).
  Car 3 takes the 3800 m corner in every run. The cars behind in the two weaker runs never fell
  below 50 km/h: ordinary racing, not offs.

## Measuring

- `GT4_PHYS_TRACE=path` (plus `GT4_PHYS_TRACE_FRAMES`) writes every frame's car blocks and the
  conductor's clock. Readers: `py -3 -P tools/phys_trace.py info|diff|drift`.
- `tools/phys_run.ps1 -Out dir [-Env "set GT4_PHYS_DIV=6&& "]` is one hidden autodrive race (Arcade,
  `--race`, `GT4_AUTODRIVE`) with a trace. Races are deterministic run to run, so `diff` of two n = 1
  runs is "identical", ignoring heap pointers.
- With either variable set, gt4.log gets `physics: step mean/max us` every 600 frames.
- `GT4_PHYS_KICK=frame[,scale[,car]]` scales that car's velocity (default car 0, 1 + 1e-6) at that
  trace frame: a chaos baseline, and a way to draw independent races.
- `GT4_PHYS_PROBE=from,to,every` steps those frames twice from the same state (at
  `GT4_PHYS_PROBE_DIV`, default 6, and at the race's own n). It logs the conductor words whose change
  ratio differs most, and each car's velocity change along and across its path, binned by clear air,
  within 8 m, slipstream, off the tarmac and braking.
- `GT4_PHYS_TICKLOG=frame[,frames[,1]]` logs car 0's wheel 0 contact (ground, compression, damper
  velocity, spring, damper, body height) after every tick of those frames; with `,1`, the mean per
  tick index over them of the four wheels' load, spring and damper and the body's vertical
  acceleration.
- `GT4_PHYS_WATCH=<hex offset in car 0>[@frame]` (with `GT4_WATCH_VPTR=0:0:0`) write-watches a car
  field; `tools/addr2func.py` names the writer.
- Run traces one at a time. Two at once slowed each to about a tenth of real time after 90 s.
