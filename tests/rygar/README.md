# Rygar Edition's tests

What the mod is and how it is built: [docs/RYGAR-EDITION-PLAN.md](../../docs/RYGAR-EDITION-PLAN.md).

| Run | Tests | Needs |
| --- | --- | --- |
| `run_unit.sh <GT4.iso>` | The rules without the game: penalties, payouts, plans of the weather, circuits, medals, models, what throws shadows, a mod's switches | clang++ or podman; the disc is optional |
| `check_build.py` | That every override of GT4's code is in the build | a build |
| `check_clean_laps.py` | GT4's own driver laps each course without a penalty for leaving the track | a build, the disc |
| `test_race_e2e.py` | Penalties, disqualification, fuel, in races set up directly | a build, the disc |
| `test_start_e2e.py` | The standing and the rolling start; the run-up on every course for two cars or more | the same |
| `test_crest_e2e.py` | Reverse Deep Forest, whose start runs up over a crest: every car on the road, and its replay; without mods, with them, and with mods that are gone since | the same |
| `test_weather_e2e.py` | Rain, snow, night, the sun's shadows, grip, tunnels, forecasts, wet replays, exhaust flames at night | the same |
| `test_snow_tyres_e2e.py` | Snow tyres: what they hold on snow and tarmac, the player's stop, when the computer's drivers change to them and back | the same |
| `test_snow_tyres_career_e2e.py` | The same tyres from the shop into a race and its pits, in Arcade, in a replay; with mods, and with mods that are gone since | the same |
| `test_career_e2e.py` | Qualifying, championships, what is paid, replays, through GT Mode's menus | the same |
| `test_championship_grid_e2e.py` | A championship with Extended Grid left and gone on with another day: without mods, with them, and with mods that are gone since | the same |
| `test_grid_page_e2e.py` | The page before a championship's round: no car's name reaches its lap time, and no times where there was no session | the same |
| `test_free_qualify_e2e.py` | GT4's own practice before a championship's round, on grids of six and more: the places and the lap times; without mods, with them, and with mods that are gone since | the same |
| `test_dealer_e2e.py` | The used car dealer, Buy Used, an event's rules | the same |
| `test_earned_prizes_e2e.py` | Prize cars that GT4 only shows at their maker's, for sale once earned: also when the randomizer gave another car for them; without mods, and with mods that are gone since | the same |
| `test_event_rows_e2e.py` | The rules' row on every event's page, in every hall and at every maker's, against the disc's tables | the same |
| `test_codes_e2e.py` | The cheat codes at any time: money and licences, with the Quick Menu shut on the way, with buttons held | the same |
| `test_texture_names_e2e.py` | The names a texture pack goes by, when the look through it is done early and late | the same |
| `test_mirror_e2e.py` | The mirror shows the whole course, or what GT4 has for it | the same |
| `test_auction_e2e.py` | Z-tune's Auction in the dealer's cards, and as Z-tune draws it with the dealer or the edition off | the same |
| `test_circuit_e2e.py` | Every open trial of the Circuit Experience driven, cups, prizes (paid as a race pays its own), restarting, records | the same |
| `run_gearbox.sh` | The real gearboxes without the game: clutch, stalling, shifts, heat, wear, their sounds | clang++ or podman |
| `test_gearbox_e2e.py` | A driver with a clutch pedal and an H-shifter in the running race: the three kinds of gearbox, the start, changing down, the display, what is heard, the clutch's wear and GT Auto, replays, a ghost, and that every other car is GT4's | a build, the disc |
| `test_settings_e2e.py` | The pages on the game's Options screen, everything switched off, tips | the same |
| `test_mods_e2e.py` | Installed mods with switches of their own | the same |
| `test_car_mods_e2e.py` | Cars a mod adds, with engine sounds bigger than the disc's and a detailed model (`made_car.py`), whose livery has to be whole: in a race without mods, with them, in grids of 64 and 128, and in a career whose mod is gone since | the same |
| `test_garage_e2e.py` | GT Mode's garage page and its buttons with most of Z-tune's features off, with all on, without mods and with a car whose mod is gone; the garage opened from an event, the Event Synthesizer and the Championship Builder, and back | the same |
| `test_newsave_e2e.py` | A new career's first hour: no car, no licence, the first cup, the first car bought | the same |
| `test_synth_e2e.py` | Z-tune's Event Synthesizer and Championship Builder with the edition on | the same |

The disc image is the one `tools/dev setup --disc` was given, or `GT4_DISC`. The tests with Spec II's content also need its
image (`--specii`, `GT4_SPECII_IMAGE`); without it they are skipped.

`tools/dev test rygar`, `tools/dev test test_race_e2e` or `tools/dev test TestWall` runs them all, a file's classes or a
class, each in a game of its own, on a copy of the build ([docs/DEVELOPING.md](../../docs/DEVELOPING.md));
`side_by_side.sh <file> [at once] [Class…]` a file's classes on the build itself. The games are hidden, silent
and run at low priority. No more than two are open at once however many tests are started (`tools/gt4_games.py`), and none outlives
its test. They run at 12 times real time, races through the menus at 16 (`GT4_TEST_SPEED=1`: to watch one): waits count on the
game's clock (`Career.wait`), and a race that is measured stands and goes on by `step` (`common.still`). The first run makes a memory card in `build/rygar_card`.

The launcher's side of it is in [tests/launcher](../launcher).
