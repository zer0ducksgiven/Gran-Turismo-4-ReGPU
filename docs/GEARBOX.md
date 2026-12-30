# Real clutch and gearbox

A feature of Rygar Edition, off as shipped (`rygar_on = gearbox`; "Real clutch and gearbox" in the launcher and in the game's
Options). A player who has set up **both a clutch pedal and an H-shifter** drives each car with the gearbox the real one has: the
engine turns by itself, the clutch slips, heats up and grabs, a gear grinds when it is forced, and the engine stalls. Whoever has
only one of the two, or neither, drives as GT4 has it, and so does everybody with the feature off.

The behaviour follows BeamNG.drive's as its own documentation and its players describe it. No code and no data of it is here:
the model below is our own, built on GT4's car.

## What the player gets

| The car has | Shifter | Clutch |
|---|---|---|
| H-pattern (557 cars) | The lever's gate is the gear. The paddles do nothing | The pedal, for pulling away and for every change |
| Sequential (87) | The paddles, or a sequential lever bound to them. R, N, 1, 2 ... | The pedal to pull away; changes go in without it, up at full throttle |
| Paddles (18) | The paddles. No N: it goes down to 1 by itself as the car stops | None: the car works it |
| Automatic, CVT, electric (83) | GT4's own | None |

The wrong one does nothing, and a line on the screen says what this car has. In H-pattern and sequential cars reverse is a gate or
a step below N; with paddles it is GT4's reverse button.

- **Stalling.** The engine dies when it is dragged under half its idle speed. The clutch on the floor, or neutral, starts it again:
  the starter takes about a second.
- **Grinding.** A synchroniser needs a clutch that is open. With it closed a gear goes in only within 115 rpm of its speed, else it
  grinds and stays out. Reverse has no synchroniser: stand still.
- **Heat.** A slipping clutch heats up: from 200 degrees a warning, from 300 it carries less and less, from 430 it burns, says so, and wears fastest.
- **The start.** On the grid the car is held and its clutch with it: the engine revs, no wheel turns, wherever the pedal is. When the
  car is let go the clutch is where the foot is, at once. Let it up with the revs high and the wheels spin; the engine won't stall in the first 0.6 s.
- **Changing down without a blip** drags the driven wheels. A tyre dragged past its grip holds less to the side, 38 % at worst: in an NSX
  the back comes round, a front-driven car goes a little wide, a four-wheel drive is in between. Match the revs and nothing happens.
  GT4's stability aid works against it as against any slide.
- **Wear** (`rygar_gearbox_wear`, on): ground gears lose their synchroniser and, in the end, the gear; an engine turned past its red
  line by a shift into too low a gear loses power. Those last until the race ends or the car has been in the pits.
- **The clutch wears for good** in a car you own (with the same switch). Every slip takes some: a calm start 0.4 %, a hard one 1 %, five
  seconds of riding it 3 %. A worn clutch bites higher up and over less of the pedal's way back, holds less, and past 60 % slips under power;
  from 55 % a message says so, once a race. **GT Auto's New Clutch** says how worn it is and fits a new one: Cr. 1,000 for the car's own,
  1,700, 2,700 and 4,700 for the upgraded ones, which is what the shops ask. Z-tune's Full Restoration renews all of the car's.
  Arcade's, a licence's and a mission's cars are lent and have new ones.

| Clutch | Holds | Bites between (0: foot off, 100: floor) |
|---|---|---|
| The car's own | 1 | 20 and 75 % |
| Single-plate | 1.25 | 28 and 73 % |
| Twin-plate | 1.55 | 36 and 69 % |
| Triple-plate | 2.0 | 44 and 65 % |

**On the screen** the clutch pedal is an amber bar in a frame of its own, left of the brake's. In the cockpit's dials it is an arc by the
speedometer; the brake's frame, the gear and the speed move in a little to make room. "Throttle and brake" in the Race HUD options hides all three.

## Which car has what

[car-gearboxes.csv](car-gearboxes.csv) has 745 with how sure each is: the disc's 722, the 13 it hides (Z-tune) and 10 that only Spec II has. `tools/gearbox_table.py` makes `src/hal/rygar/gearbox_data.h`
from it (`--check` tells whether it is up to date). What was decided where the real car leaves it open:

- Sold with a manual and an automatic: the one GT4's number of gears belongs to.
- Race cars GT4's makers thought up: sequential.
- Not found out for certain: what cars of its kind have, and the list says so (`inferred`). The Mazda MX-Crossport '05, a design study
  nobody wrote about the gearbox of, is a manual, which its six gears fit.
- **A mod's car** ([MODS.md](MODS.md)) has its donor's, and so has the stand-in for one whose mod is gone.
- A car in no list and with no donor stays GT4's altogether: the lever presses GT4's shifts, and nothing is said.
- An upgraded gearbox doesn't change the kind; only its ratios are GT4's new ones.
- CVT, hybrid and electric drivetrains stay GT4's whatever the list says (`plain`, `src/game/runtime/gearbox.c`).

## The model

`src/game/include/gearbox.h`: numbers in, numbers out, no game in it. A physics tick is cut into steps of half a millisecond.

- **Clutch.** Dry friction, solved implicitly: each step either stops the slip or gives all the clutch has, so it neither creeps nor
  chatters at any physics rate. The car's own carries what the engine pulls at most plus what stops it from the red line within a second.
  Wear goes by the work done slipping: 8 MJ is the end of it. The torque comes through the springs of the disc, which is the jerk of a dumped clutch.
- **Closed and in gear** it is GT4's own equation, with the engine's inertia on the axle as GT4 has it. In gear a car pulls as it does
  without the feature: 80 to 98 km/h and 115 to 140 km/h take the S2000 the same time to the millisecond, at 60 and at 360 Hz.
- **Engine.** GT4's torque for the throttle. Under it an idle control, a misfire near a standstill, friction, the starter.
- **H-pattern.** A free input shaft with oil drag; the synchroniser pulls it to the gear's speed.
- **Sequential.** Dogs: a pull cuts the engine for 75 ms. Down without the clutch it wants a blip. Two pulls queue.
- **Paddles.** 200 ms, the car's own clutch and blip; a change down that would over-rev the engine is refused.

- **Tyres.** `gt4_gbx_side`: GT4's tyre gives its side force without asking what the engine drags along it. This takes that share away once the
  tyre slides, until it rolls again.

The numbers' sources are at the constants. Pulling away takes skill, so times from a standstill are the driver's: 0 to 100 km/h in the S2000 took 6.3 s with a clean
start, and takes 7.0 s with GT4's.

## In the race

`src/game/runtime/gearbox.c` stands between the model and GT4's car.

- **The control packet.** GT4 records 16 to 22 bytes a frame of what the driver does; replays and ghosts are those, driven again. The
  clutch and the lever go behind them: `0x16` = `0xC0 | kind << 4 | wear << 3 | clutch` (1 the car's own to 4 a triple-plate), `0x17` the lever
  (0 N, 1 to 11, 15 R) and in its upper half the clutch's wear when the race began, in fifteenths, `0x18` the pedal,
  and the count (byte 3) is 9. The model reads nothing else, so a replay is what was driven to the centimetre and the rev, also on a build
  with the feature switched off or Rygar Edition off. A packet without the bytes leaves the car to GT4 bit for bit.
- **Replays of the feature's first build** have 0 for the clutch. They play with that build's: one clutch, no held start, no tyres dragged loose.
- **Your clutches** are in `rygar.ini` beside the memory card, `[clutch]`, `<car>@<the day it came in>` = the four clutches' wear in 1/100000. It is
  written when the game saves. With the feature off it is left alone.
- **An older build** doesn't know the bytes: it plays such a replay with GT4's gearbox, which drifts from what was driven.
- **A tick.** `func_003535B0` calls `gt4_gearbox_begin_tick` and `gt4_gearbox_end_tick` around GT4's drivetrain; `func_0036D818` asks
  `gt4_gearbox_torque` once it knows the load on the axle.
- **Hand-over.** Only the player, on the road, alone at the computer: the pits, the finish, B-Spec and network races are GT4's, in the gear
  the car is in, and the box starts afresh (cool, whole) when the player has the car back.
- **A time trial's ghost** keeps the state of the box from the line (`func_0035AB08`).

**What is seen.** The gear window has an N: GT4's font has one, under the letter K. The cockpit's gear and the wheel's display show it too,
and the driver's left foot follows the player's.

**What is heard.** A stalled engine is silent (GT4's drones on), GT4's own or Z-tune's simulated one. Teeth that grind and the starter are made in
`src/hal/rygar/gearbox_sound.h`, no recording is in them.

## Tests

| | |
|---|---|
| `tests/rygar/run_gearbox.sh` | The model and the sounds without the game: launches, stalls, every shift, heat, wear, the four clutches, the held start, every physics rate, a driver who does anything at all |
| `tests/rygar/test_gearbox_e2e.py` | Driven in the running race: the three kinds, which car has which, sound, the start, changing down into a bend, the display, wear through a career with GT Auto and the tuning shop, replays from memory and card, the feature gone since, a ghost, and that everybody else's car is GT4's |
| `tests/launcher/page.mjs`, `Settings.cs` | The wheel's setup with clutch, seven gears and reverse; the switch |

`set_wheel` with `rig=true` gives the test's driver a clutch and an H-shifter ([AUTOMATED-TESTING.md](AUTOMATED-TESTING.md)).

## Not done

- Tests with real pedals and shifters: the automated ones have made-up hands and feet. With a wheel it is tried by playing.
- A handbrake that opens the clutch, launch control, flat shifting: none of these cars' gearboxes do more than the above.
