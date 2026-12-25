# Rygar Edition's tests

What the mod is and how it is built: [docs/RYGAR-EDITION-PLAN.md](../../docs/RYGAR-EDITION-PLAN.md).

| Run | Tests | Needs |
| --- | --- | --- |
| `run_unit.sh <GT4.iso>` | The rules without the game: penalties, payouts, plans of the weather, circuits, medals, models, a mod's switches | clang++ or podman; the disc is optional |
| `check_build.py` | That every override of GT4's code is in the build | a build |
| `check_clean_laps.py` | GT4's own driver laps each course without a penalty for leaving the track | a build, the disc |
| `test_race_e2e.py` | Penalties, disqualification, fuel, in races set up directly | a build, the disc |
| `test_start_e2e.py` | The standing and the rolling start | the same |
| `test_weather_e2e.py` | Rain, snow, night, grip, tunnels, forecasts, wet replays, exhaust flames at night | the same |
| `test_career_e2e.py` | Qualifying, championships, what is paid, replays, through GT Mode's menus | the same |
| `test_championship_grid_e2e.py` | A championship with Extended Grid left and gone on with another day: without mods, with them, and with mods that are gone since | the same |
| `test_dealer_e2e.py` | The used car dealer, Buy Used, an event's rules | the same |
| `test_auction_e2e.py` | Z-tune's Auction in the dealer's cards, and as Z-tune draws it with the dealer or the edition off | the same |
| `test_circuit_e2e.py` | Every open trial of the Circuit Experience driven, cups, prizes, restarting, records | the same |
| `test_settings_e2e.py` | The pages on the game's Options screen, everything switched off, tips | the same |
| `test_mods_e2e.py` | Installed mods with switches of their own | the same |
| `test_newsave_e2e.py` | A new career's first hour: no car, no licence, the first cup, the first car bought | the same |
| `test_synth_e2e.py` | Z-tune's Event Synthesizer and Championship Builder with the edition on | the same |

`GT4_DISC` names the disc image. The tests with Spec II's content also need `GT4_SPECII_IMAGE`; without it they are skipped.

`side_by_side.sh <file> [at once] [Class…]` runs a file's classes each in a game of its own. The games are hidden, silent
and run at low priority. No more than two are open at once however many tests are started (`common.py`), and none outlives
its test. They run at 12 times real time, races through the menus at 16 (`GT4_TEST_SPEED=1`: to watch one): waits count on the
game's clock (`Career.wait`), and a race that is measured stands and goes on by `step` (`common.still`). The first run makes a memory card in `build/rygar_card`.

The launcher's side of it is in [tests/launcher](../launcher).
