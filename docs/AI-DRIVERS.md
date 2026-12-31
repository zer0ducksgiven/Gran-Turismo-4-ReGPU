# The computer's drivers

GT4's own drivers follow a line of the course. They slow down for the next corner and know nothing of what is beside them, so they
drive into whoever is on their line. Their brakes and corner speeds come from the course's own surface, so on a course that never had
rain or snow they go on as if it were dry.

With `ai_drivers = modern` (or `auto`, which is that with Rygar Edition on) the port's own drivers take over in ordinary races:

- they know how wide the road is, up to the first wall, and use it;
- they see every car near them, the player's above all: they leave room beside them, stop behind them, and go by where there is room;
- they want to get by a player who is slower than they are, and keep at it;
- they leave the room there is on the road, and don't leave the road for it: at its edge they keep their place, or fall in behind;
- they brake and corner for the ground there is, wet, white or dry, corner by corner;
- whoever runs into another car has the penalty, not the one who was hit.

`ai_strength` (80 to 110) is their pace in percent of what the event asks of its drivers: 100 keeps each event's own difficulty.

Licences, missions, demos, time trials and split-screen races keep GT4's drivers, and so does B-Spec. A replay is driven by the drivers its race had.

## Where it is

| File | What |
| --- | --- |
| `src/game/include/ai_driver.h` | How a driver thinks: plain arithmetic, no game in it |
| `src/game/runtime/ai_driver.c` | What it thinks with: the course's line, the cars, the brakes and tyres; the pedals; contacts; the replay's word |
| `src/hal/ai_road.cpp`, `ai_road.h` | The setting, and the road's width measured on the course's mesh |
| `src/game/include/ai_race.h` | What the rest of the game sees of it |
| `func_003F3400.cpp` | The control stage's call for a computer's car: `before`, GT4's driver, `after` |
| `func_00464868.cpp`, `func_004649F0.cpp`, `func_00463C28.cpp` | The point GT4's driver aims at, moved sideways; which line it is on |
| `func_004674F0.cpp` | GT4's speed for a corner, for the ground in this weather |
| `func_0045F340.cpp`, `DynamicsConductor__issueCrashEvent.cpp`, `rygar_race.c` | Contacts, whose fault they are, and the penalties |
| `DynamicsConductor__ControlEnemySpeed.cpp` | GT4's rubber band, off for these drivers: they are as fast as their car |

## How it works

GT4's driver (`func_00465078`) still runs for every car and steers it: towards a point some way ahead on the racing line (line 6). Ours
moves that point sideways by the car's *offset* and sets throttle and brake afterwards. So the cars keep GT4's way of moving, its gears
and its way of backing off a wall, and a car in the pits or on an errand is GT4's altogether. A car that finds its way back after a spin
aims at a point near it (GT4: 40 m on, behind the wall in a hairpin) and keeps to the corner's speed; when it ends up against the same wall
again it is slower and further from that wall each time.

**The road.** When a race is set up, the line is sampled every 4 m: its place, heading and bend, and the paved road on both sides.
The width is walked out on the course's triangles, 25 cm at a time, until the paving, the track's limits (`road_map.h`, the ones the player is
judged by: an escape road or a cut is no road) or a wall ends it (15 m at most). The line's own
height is rough, metres off the tarmac in some dips and on some crests, so the road is followed from one point to the next.

**Looking.** Once a game frame, before anybody drives, every car's place on the line, its offset, speeds and size as it stands are
written down (`gt4_ai_look`). All drivers of a frame decide on this same picture. That is why they may think on several cores at once
(`car_pool.cpp`) and the race is still the same to the last bit.

**Corners** (`ai_corners`). For every piece of the line within braking distance: how hard must I brake now to have its speed there? The
speeds are GT4's own, with the event's numbers in them. GT4 rolls dice at each corner (up to 15 % either way); ours have a level of
their own and vary a little from lap to lap. What the brakes can do comes from the car's tyres and the ground 1.5 s ahead.

**Traffic** (`ai_plan`), once a frame for each car:

1. How far may it go to each side: the road (`ai_lane`: wherever it is now, it can still be back on the road where that gets narrow),
   and the cars beside it or diving up alongside before
   turn-in. Two cars that share a corner share its road: the one outside reserves the inside car's apex corridor ahead of time,
   keeps a small grip reserve instead of inflating outside corner speed, and steers out urgently without overshoot. Where there
   is no room for both, the one behind lifts, early enough to fall in; where there is none for three, the one in the middle. The road
   comes before the others: the one ahead comes as near to them as it must to stay on it, and keeps its place there.
2. Where to: the line, where it is now, past a car ahead on either side, or smoothly off the racing line when a clearly faster
   or lapping car closes from behind (committing to one clear side without moving under braking or crossing the faster car's
   path). Each is weighed: the time lost behind the slower car, the longer way, whether the road is wide enough until it is
   past, whether there is time to cross, and avoiding late dive-bombs into sharp corners. It keeps to the side it has chosen,
   and gives up for a while if it gets no nearer.
3. How fast: never faster than it can stop behind the car before it, should that one brake as hard as it can. Behind one that stands it
   stops far enough back to drive round it, at walking pace if it has to.

**Keeping to it.** A car comes a third of a second after the point it steers for, and cuts bends. So it aims beyond its place by 1.3 m for each metre
it is beside it, and in from the edge when it is about to be over it (`gt4_ai_aim`); carried wide, it lifts.

**Getting by the player.** A driver that is held up by a slower player for a second or two goes for it. It follows closer (`ai_chase`), since nobody
gets alongside from far back; a gap counts that is wide enough between the player and the road's edge for the next seconds (`ai_beside`), not only one
where it could hold one and the same place all the way; it goes for the inside of the corner to come; and once it has begun it stays on its side
instead of going back to the line before each bend. On the inside, with its nose no more than a metre behind the player's, the place is its own;
further back, or on the outside, it is the one to give way, by as much as it takes to fall in and no more. For 15 s it doesn't
move over for the one it has just passed.

The player gets 30 cm more room than another computer's car, and a longer gap as long as nobody wants to get by: nobody can tell what they will do.
A car about to be lapped — or clearly outpaced on a straight or gentle bend — moves smoothly off the racing line and holds a
predictable side until the faster car is past. A car coming in for a pit stop does the opposite as the pit entry approaches:
it lines up on the pit-entry side of the track instead of yielding or overtaking away from it, lifts to tuck in behind traffic on
that side, and eases off if carried wide in a fast turn before handing over to GT4's pit-in line; other drivers keep seeing it
until it reaches the pit lane surface.

**Slippery roads.** All limits scale with the ground's grip. The pedals are felt for as well: throttle and brake come back as soon as a
wheel turns, or stands, more than its tyre likes, and a slide is caught off the throttle. More room is kept beside others.

**Faults** (`ai_blame`). At each contact: the two cars' speeds before it, where one was relative to the other, and the way of the push.
Nose to tail it is the one behind; side to side the one that moved over. A player who isn't at fault gets no penalty for the contact, nor for
the wall, the grass or the impact in the two seconds after it. A player who is, does.

## Tyres

With `snow_tyres` (Rygar Edition) they choose their own tyres: snow tyres on a white grid, and a stop to change to them or back when that wins more
time than it costs ([RYGAR-EDITION-PLAN.md](RYGAR-EDITION-PLAN.md), 5.11). They plan their speeds with three fifths of what snow tyres add on snow, and
are 9 % faster there than on sports tyres (Autumn Ring, white); with four fifths they gain another 2 % and slide three times as often. In the snow on
these tyres they don't feel for the pedals, which costs more than it saves, and don't aim beyond their place: asked for more sideways the car lets go.
`GT4_RYGAR_TYRES` (0 to 12) puts every car on that kind of tyre at the start, for tests; `gt4.log` says who comes in, when and what for (`tyres:`).

## Replays

A replay holds the player's inputs, and the computer's cars drive again. The word that says whose drivers they were and how strong is
kept in the upper bytes of the physics rate's tag (`func_0034DB30.cpp`), where older replays have 0: GT4's own. When the drivers change in a way that
makes them drive otherwise, `VERSION` in `ai_driver.c` goes up; a replay of drivers this build doesn't have is driven by GT4's. The drivers of 0.10.7
and 0.10.8 (`VERSION` 1) are kept in `include/ai_driver_1.h` for the replays of then, those of 0.10.9 to 0.11.3 (2) in `include/ai_driver_2.h`,
and those of 0.11.4 and 0.11.5 (3) keep the pre-pit behaviour; `GT4_AI_VERSION=1`, `2` or `3` races with them (tests).

## Looking at it

`get_race_state()["ai"]` has what each driver thinks (offset, where it wants to be, the speeds it allows itself, who holds it up) and the last
contacts with their fault. `get_ai_line` is the line with its road.

```bash
python3 tests/ai/race_report.py --course autumn --sky 5 --human 0.8               # a race in numbers
python3 tests/ai/race_report.py --course autumn --sky 5 --human 0.8 --drivers 2   # the same with GT4's drivers
```

`GT4_AI_DRIVERS` (0 auto, 1 modern, 2 original) and `GT4_AI_STRENGTH` go before the settings, for tests. `GT4_AI_LOG=1` writes each
driver's numbers from the event to the log.

## Tests

- `tests/ai/run_unit.sh` (in `tools/dev test`): the arithmetic, and whole fields racing on made-up tracks without the game.
- `tools/dev test ai`: races in the game, dry, wet and white, with a slow player who looks at nobody and one who stands on the line; whose fault a
  contact is; the same race on one core and on several; whose drivers a race has.
- `TestReplay` in `tests/rygar/test_career_e2e.py`: the replay is the race.

With GT4's drivers chosen the race is bit for bit what it was before (`GT4_PHYS_TRACE`, eight cars on Autumn Ring and Suzuka, with Rygar Edition, in rain and
without it).
