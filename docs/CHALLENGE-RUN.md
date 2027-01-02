# Carzlocke (the challenge run)

A mode of its own on the title menu: a random career with rules of its own, where a lost race costs the car it was lost in.
This page is how it works in the port.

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

SELECT on the map gives the run up for a new one, asked twice (`RunMenu`'s `onKeyPress`, then `run:renew`, as after a finished run).

Whenever the map comes up (`runSync`) the game's money and garage and the run's are made one: what was won, bought or sold on the
game's pages counts for the run, lost cars leave the garage (`lost.N` in `run.ini`), sold ones leave the run.

The map's pictures are made by `tools/run_art.py` (drawn, `assets/run/`, `src/hal/run_art.h`) and `tools/run_models.py`
(`src/hal/run_models.h`), and put into the page's pack by `hal::RunVolume`. A run's race is one event of the port's own
(`am_zzrunx_0001`), whose row and rivals are filled in when the game reads them (`RunRow`, `RunPool`).

`GT4_RUN_SEED` sets the seed of a new run (tests); `GT4_RUN_PLACES=116` gives the next races these places without driving them.

`GT4_RUN_FORCE="stop=9,cars=16,sky=2,hour=5,luck=3,twist=6"` puts one thing everywhere (the numbers of `run_core.h`'s enums), for a
look at it; `stage=8,money=90000,best=8` begins a run there (8 is the finale).

The bosses go by their theme until their names are chosen.

## The finale

After the eighth boss. Two rows of stops, then four finalists, each one against one with cars of a theme of their own, and the champion.

- A car that has won a race there is **spent**: it may not race again while another car is left that has not. With none left it may, tired: the rival is 6 points stronger.
- A lost race costs the car, as ever, and the same race waits for the next one. From the first finalist on nobody sells a car, so a garage that runs out ends the run.
- There is no luck between its stops. The champion's end is the page `won`.

## Twists

`MakeRace` puts them on some hard and elite races, for a fifth more money and a slightly weaker rival. What the race itself has to do
asks `gt4_run_rule` (`src/game/include/run_rules.h`):

| Twist | Where |
|---|---|
| Worn tyres, tyres that wear fast | `gt4_run_step`: the wear on the player's wheels, or the thresholds for everyone. `RunRow` turns tyre wear on |
| You start last | the rules' own start place |
| Ballast | `gt4_run_numbers`: a tenth more weight |
| Driving aids off | the aids option, and `gt4_run_sheet` |
| No instruments | `gt4_hud_show` |
| Manual gearbox | `gt4_run_step`; not for a CVT, a hybrid or an electric car |
| The others get a head start | `gt4_run_delay`: GT4's own hold of a driving mission, four seconds |
| View from the car only | `SkipViews` in `iop_pad.cpp` |
| Double or nothing | `Launch` and `Lost` |

## The sale

The Auction's own two pages (`AuctionMenu`, `AuctionBid`: [AUCTION.md](AUCTION.md)), with the run's two cars as the lots (`LoadRun` in
`auction.cpp`, `SaleLots` in `run_play.cpp`). Bids open at half of what the run's dealers ask and rivals stop at 15 percent over it. What
became of each car is kept in `run.ini` (`sale0`, `sale1`), never in the card's `auction.ini`. With the Auction switched off in Z-tune the
sale is a lot with prices.

## What the runs leave behind

`memorial.ini` in the run's folder outlives a run: the last 24 cars lost, and the records (runs, races won, best stage, times champion).
The Memorial beside the Garage shows them in the lot's list (view `memorial`).

Getting further than ever before opens another barn for a new run to start from (`BarnFrom`): a kei car at stage 3, a classic at 5, four-wheel
drive at 7, and after becoming champion a car with no money at all. Nothing is ever taken away, and none is a head start.

## A race's length, grid and weather

- **Laps** go by the car you bring: three at most under 150 HP, four under 250, five under 400, six above. A boss has one more, from 150 HP.
- **Grids**: six cars, sometimes eight from stage 2. A full grid has 10 to 16, and its top third counts. Pink slips and bosses are one
  against one. The player starts two places behind the place that is needed, however many cars there are (`StartPlace`, `gt4_run_place`).
  `gt4_grid_run` makes room for the race's cars whatever the grid option says; the memory for 16 is always there.
- **Weather and hour**: Rygar Edition's, with the mod on or off (`hal::RunWeather`, `RunSky`). The hour stands still, and both are on the
  race's card. Never in the first race; storms from stage 3. Rivals are 4 points weaker in rain and 10 in a storm, which the player starts at
  the target's place, and
  those with a better drive than the player's car are left out. No snow (`GT4_RUN_FORCE=sky=4` still shows it): driven by a rival's driver, a
  rear-wheel drive car came 8th of 10 and 15th of 16. The old
  renderer can't draw it, so there it is left out.

## Parts

Only what makes the car better is offered (`Better`): each part is tried on a copy of the car and the game's own power and weight
decide. Never a grade the car has or is past, never one that costs power, never NA tuning on a car with a turbo or a supercharger. One
of the three is always for power, if there is any left. A car with nothing left to improve earns money instead.

The stage's power limit is for the rivals (`Rivals`). The player's car may be past it, and pay well for that: rivals stay at the limit.

## Luck

After a stop, `MakeLuck` may put something on the way to the next one (a bit under half the time, never the same twice running, nothing
that costs much): a sponsor, spare parts, a raffle's car, a crowd or none, an old insurance policy, tired or practised rivals, a flat
tyre, a ticket, a stone, rain, a bet, a hitchhiker. What it does to the next race is `next` in `run.ini`, and is on that race's card.

| Stop | What it is |
|---|---|
| Pink slips | one against one: win their car, or lose yours |
| Full grid | 10 to 16 cars |
| The funfair | a wheel, up to three spins: money, a part, a car |
| Two crates | open one of them |
| Swap meet | your car for an unseen one, 88 to 145 percent of its power |

A car that is given goes through `Gift`: it can be turned down for cash, and is cash when the garage is full.

## Who you race

Rivals go by the car you bring, never by the stage's cap:

- `MakeRace` rolls how strong the strongest rival is, in percent of your car's power: the run's first race 78 to 84, easy ones
  84 to 90, hard ones 90 to 96, elite races 96 to 102, bosses 95 to 102. A boss's car is the nearest one of its theme.
- `RivalPower` takes 6 points off in stage 1 and 3 in stage 2, 1.5 for each part you fitted (up to four) and up to 4 when the car is near the cap, so tuning and buying pay.
- `Ahead` compares cars of different weights: seconds for a straight, and power for weight. Horsepower alone puts a 135 HP hatchback beside a 57 HP kei car.
- `Launch` draws from the cars no faster than that. Few on the disc are as slow as a junker, so it also takes the next ones up and
  holds everybody back on the throttle by as much.
- Rivals are cars as sold, on N3 tyres like the ones you buy (`gt4_run_stock`). GT4's own rows have S2 tyres, and half have an event's tuning.
- Tyres are parts (kind 25, the front pair; the rear one is fitted with it). A parts stop has sports tyres 38% of the time, 60% for a car of 120 HP or more, and racing ones 1 to 8%, from the third stage on (`Candidates`).
- Rygar Edition's used car dealer is left out while a run is on: the run's cars go into GT4's own lot, whose widgets it takes away (a crash as the lot opened).
- The drivers' corner speed and braking go from 80 to 97 percent over the stages, 2 more in hard and elite races (the Sunday Cup has 85); there is no rubber band.

To check a change, drive it: `GT4_AUTODRIVE=1 GT4_AUTODRIVE_AI=1` puts a rival's driver in your car, as quick as theirs, so the result is the
car's. `GT4_AUTODRIVE` alone is a B-Spec novice, who is last in anything.
