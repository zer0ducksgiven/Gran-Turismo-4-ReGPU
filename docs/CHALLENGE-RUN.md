# Challenge run

A mode of its own on the title menu: a random career with rules of its own, where a lost race costs the car it was lost in.
This page is how it works in the port. What is there so far is most of a run: its map, races, lots, parts and bosses.

## The player's career and the run's

`src/game/runtime/challenge.c` packs the player's career in memory with the game's own save code when a run is entered, and puts
a new career in its place (packed once at the game's first page, before any save is read). The title menu puts the player's back.
The options stay the player's throughout.

Three things are not in the game's pack, or do not come back as they went, and are seen to there:

- the credits and the garage file's check word (they are in the garage file's head). A new run after a finished one keeps the file's
  key, save count and check word, or the game would take the card for another one;
- the diary: loading one adds to the entries that are there, so its ring is emptied first;
- `ExistValidGameData`.

The run's save, garage file and our own files go in `challenge/<card>/` beside the memory cards (`hal::CardUse`, iop_mc.cpp). What the
port keeps in memory for a card (custom events' results, XP, the Synthesizer's and Championship Builder's choices, Rygar Edition's
circuit) changes over with it (`hal::...Card`). Money cheats do nothing in a run.

## Races

`run.ini` in the run's folder is written after every step.

| What happens | What the run does |
|---|---|
| A race starts (`RaceBase::raceStart`, not a replay) | `racing=1` |
| It is finished | its place is noted, `finished` goes up |
| Exit or Retry on the pause menu | a loss at once. Retry is off in a run, there and after the race |
| The game stops in the middle | next time the race may be run again (`again=1`). If that is cut off too, it is a loss |

## Names

A car keeps GT4's name for it, with a word before it for what it has been through (`WordFor`): Pristine, Tidy, Tired, Worn or
Rusty by its distance, Tuned with three parts, Proven at four wins, Legendary at eight. The game's own `get_name` and
`get_short_name` ask for it (`gt4_run_name`), so every page of GT4's shows it while a run is on.

The menus' changes are in `src/hal/challenge_pages.cpp`; they ask with `GetFormatString("@synth", "run:...")`, whose verbs are
listed in `src/hal/challenge.cpp`.

## The run itself

`src/hal/run_core.cpp` has the rules and draws everything from the seed: stages, races, lots, prices, bosses.
`tests/challenge/sim.cpp` plays them thousands of times without the game. `src/hal/run_play.cpp` is a run as it is played: it
keeps where the run is in `run.ini`, says what each part of the page shows, and what a press does. The page's script
(`PageScript` in `challenge_pages.cpp`) only does what needs the game: make a car, drive another, fit a part, start a race.
The verbs between them are listed above `runplay::Do`.

Its own pages, in GT Mode's project:

| Page | What it is |
|---|---|
| `RunMenu` | the stage's map, on the World Map's own ground, with 3D models as stops and the ways between them |
| `RunRace` | the race's card: the course's photo and map, what is needed, what it pays, the car |
| `RunPop` | a pop-up with a drawn scene, over the map: stories, results, the end |

The rest is GT4's own pages, given the run's things while one is on: a lot is `UsedCarRoot` and `BuyCarRoot`, a new car
`GetCarRoot`, parts `TuningApplyRoot`, the garage `GarageRoot`. `start_page` brings them back to the map (`WayBack`). The game
asks `gt4_run_price` what a lot's car costs. `runNext` asks what is due (`State`) and opens it.

Whenever the map comes up (`runSync`) the game's money and garage and the run's are made one: what was won, bought or sold on the
game's pages counts for the run, lost cars leave the garage (`lost.N` in `run.ini`), sold ones leave the run.

The map's pictures are made by `tools/run_art.py` (drawn, `assets/run/`, `src/hal/run_art.h`) and `tools/run_models.py`
(`src/hal/run_models.h`), and put into the page's pack by `hal::RunVolume`. A run's race is one event of the port's own
(`am_zzrunx_0001`), whose row and rivals are filled in when the game reads them (`RunRow`, `RunPool`).

`GT4_RUN_SEED` sets the seed of a new run (tests); `GT4_RUN_PLACES=116` gives the next races these places without driving them.

Not there yet: the finale, the twists other than double or nothing and no driving aids, bidding at the sale, the memorial and unlocks.
The bosses go by their theme until their names are chosen.

## Who you race

Rivals go by the car you bring, never by the stage's cap:

- `MakeRace` rolls how strong the strongest of the five is, in percent of your car's power: the run's first race 78 to 84, easy ones
  84 to 90, hard ones 90 to 96, elite races 96 to 102, bosses 95 to 102. A boss's car is the nearest one of its theme.
- `RivalPower` takes 6 points off in stage 1 and 3 in stage 2, 1.5 for each part you fitted (up to four) and up to 4 when the car is near the cap, so tuning and buying pay.
- `Ahead` compares cars of different weights: seconds for a straight, and power for weight. Horsepower alone puts a 135 HP hatchback beside a 57 HP kei car.
- `Launch` draws from the cars no faster than that. Few on the disc are as slow as a junker, so it also takes the next ones up and
  holds everybody back on the throttle by as much.
- Rivals are cars as sold, on N3 tyres like the ones you buy (`gt4_run_stock`). GT4's own rows have S2 tyres, and half have an event's tuning.
- The drivers' corner speed and braking go from 80 to 97 percent over the stages, 2 more in hard and elite races (the Sunday Cup has 85); there is no rubber band.

To check a change, drive it: `GT4_AUTODRIVE=1 GT4_AUTODRIVE_AI=1` puts a rival's driver in your car, as quick as theirs, so the result is the
car's. `GT4_AUTODRIVE` alone is a B-Spec novice, who is last in anything.
