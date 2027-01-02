# Regression tests

Player journeys through GT Mode, played on the real `gt4pc.exe` with the pad, on every combination of game
and save that players run. They exist because releases have needed hotfixes for crashes a short play would
have shown (0.9.1: every visit to a used car lot crashed; Select in the Quick Menu before the first car
crashed). **Every new feature and every bug fix adds or extends one**.

## The matrix

Each test runs once per combination; a test method per combination, named `test_<game>_<save>_save`:

| game           | gt4.ini                                  | new save                         | existing save                     |
|----------------|------------------------------------------|----------------------------------|-----------------------------------|
| `original`     | `vspec = false`                          | `test_original_new_save`         | `test_original_existing_save`     |
| `ztune`        | `vspec = true`                           | `test_ztune_new_save`            | `test_ztune_existing_save`        |
| `ztune_specii` | `vspec = true`, `specii_image = <image>` | `test_ztune_specii_new_save`     | `test_ztune_specii_existing_save` |

- **New save**: an empty memory card. The game creates GT4's game data on the way in (the dialogs, a driver's
  name), as on a first start.
- **Existing save**: a card with GT Mode under way. By default it is made once per run (per process: run the
  files together with `unittest discover` to make it once) by the original game
  (a new game, a cheap used car bought, back to the map) and used by all three games, as players bring
  their GT4 save to Z-tune. `GT4_REGRESSION_SAVE=<card folder>` uses a card of your own instead (the folder
  holding `BASCUS-97328GAMEDATA`, e.g. `memcard/port0`; it needs credits for a used car). Save files are
  not committed: they hold Sony's save icon and look encrypted, so they would not diff anyway.
- Each run checks it got the game it asked for, from the game itself: Z-tune's Quick Menu or the extra
  Garage button on an event's info dialog, and the `Spec II image:` lines in `gt4.log`.

## Tests

| file | journey | covers |
|------|---------|--------|
| `test_arcade_added.py` | Arcade, Single Race: along the World Circuits to the last, then along a maker's cars: each has its small picture, and the corner with its nameplate is never empty. With Spec II's image Valencia is last, open on a new save too, whose Time Trial starts there; with a mod's car a favorite and Valencia raced; then that save without the image and the mod, with Z-tune and without, its Favorites opened. | Report 150: Valencia, and the pictures of the cars Z-tune, Spec II and mods add, missing in Arcade mode |
| `test_arcade_vauxhall.py` | Arcade, Single Race: Vauxhall under UK on MakerRoot and its cars with their thumbnails and nameplates, while Opel keeps only its 7 Opel cars. Tested without mods, with Z-tune alone, with Z-tune + Spec II + Rygar Edition + a Vauxhall car mod (with favorites saved), then on that saved card without any mods, and restored. | Report 174: Vauxhall brand missing in Arcade mode |
| `test_single_layer_disc.py` | On an image of the disc's first layer alone, on one with both layers' files in one file system and on the disc as it is: the opening film (it ends by itself, there or not), Arcade's courses and a race. Then Z-tune, Spec II's image, Rygar Edition and a mod's car on the image without films, a favorite saved, and that card without any of them. | Report 171: a black screen for ever at the start, with an image of a single layer |
| `test_controls.py` | A new career with the launcher's button layout; the ghost's button changed on GT4's two button pages (controller, Driving Force Pro), and Default. A career under way given another layout, and one that keeps its own. Z-tune's modern layout on, off, and with a layout chosen in the launcher, which goes before it. W on the keyboard, with a layout where Cross is the handbrake. | The layout in gt4.ini and in the save being two different things |
| `test_coop_ffb.py` | Two games joined in co-op, each with a virtual Driving Force Pro, in the Sunday Cup's race at Autumn Ring Mini: P1 alone drives and steers, then P2 alone, and only the driver's wheel gets forces. Without mods; with Z-tune, Spec II's image, Rygar Edition and an installed mod; that card again when all of them are gone. | Reports 167 and 178: no force feedback in co-op, or the other player's |
| `test_driving_aids.py` | `driving_aids` in an Arcade race and in GT Mode's Sunday Cup, from the car's physics. A career with two cars: the option turned on later, one car given aids of its own, the option back at original. | Aids off in the launcher, on in the race and on the cars' own pages |
| `test_dropped_races.py` | The Sunday Cup's races, course and laps of each: without mods, with Z-tune, with Spec II's image and its event changes off; with that image, Rygar Edition and an installed mod, where the fourth race is won; that card again when all of them are gone. And the ten hard rallies with Spec II's image. | Report 159: Clubman Stage Route 5 twice in the Sunday Cup, and no High Speed Ring |
| `test_first_start.py` | A start without shaders kept from before, to the map and into the used car lot, looking at the room below 2 GB all the way. Without mods; with Z-tune, Spec II's image, Rygar Edition, an installed mod and a grid of 24; that card again when all of them are gone. And a game without that room, which stops and says so. | Linux: the renderer's memory filling the 2 GB that game code can reach, and the game standing still for want of a thread |
| `test_inputs_on_time.py` | A race with a virtual DualSense, and an Xbox pad (Linux, `tools/virtual_pads.py`): the stick thrown from side to side and a button tapped for a few milliseconds, followed to the simulation step that uses them (`GT4_PADLOG`). Without mods, with them, with a mod that is gone; with every processor busy; read through Wine. | Inputs up to half a second late, and presses the race never had |
| `test_launcher_garage.py` | The launcher's `--garage` on a career under way (original, Z-tune) and with no save: the figures and the garage's picture, the player's card unchanged, nothing done twice. After a reset of the graphics driver, a game that stands still is ended and another one started. | The launcher's garage showing something else than the save |
| `test_start_again.py` | A new game: the title screen's Quit, and the game opened again on that card, to the map. Without mods; with Z-tune, Spec II's image, Rygar Edition, an installed mod and a grid of 24; that card again when all of them are gone. And the heap beside another program's block of memory. | Report 137: the game closed some seconds after its second start, reading past the end of its heap |
| `test_sunday_cup.py` | The Japanese used car lot: buy the first car the credits allow, get in it. Beginner Hall, Sunday Cup: its info dialog, the first race, Entry, Start. The race (the B-spec driver at the wheel, fast-forwarded) to the prize screen. OK, Exit, back to the GT Mode map. | 0.9.1 used car lots; the Sunday Cup's info dialog crashing automated runs |
| `test_sunday_cup_win.py` | The same, won: the opponents are held on the grid, so the prize screen is a win's (the gold trophy). | 0.9.2: with Z-tune the prize screen after a win stayed on the loading screen (no heap for its model) |
| `test_synthesizers.py` | On Z-tune, win a generated race, check the balance against the quote and inspect the car card, then start, exit and continue a championship. Existing saves also play both rounds, leaving between them and collecting the prize car. On original GT4, check both builders are absent. | Extra hall and Entry screens, overlapping car name and XP, estimated prizes on Random, lost championship progress and the trophy loading hang |
| `test_used_cars_and_quick_menu.py` | Select on the map: Z-tune's Quick Menu, its Dealer button ("Please get in a car." without a car, the maker's dealer with one); the original game opens nothing. The three used car lots and a car's page in each. Buy a car; the Quick Menu's Dealer again. | 0.9.1: used car lots crashed on every visit; Select before the first car crashed (issue 80) |
| `test_valencia.py` | World Circuits with every course open: the row's last course, its sessions, Practice there and back. With Spec II's image that is Valencia: Practice, Track Meet, Photo Drive, and the Family Cup raced; then the same save without the image, with Z-tune and without. | Report 131: Valencia showed no sessions, and the next press crashed |
| `test_wheel_shop.py` | GT Auto's wheel shop: Maker Wheels (Z-tune: every maker, every Honda wheel, there and back, then quick steps), two rim makers' pages, a wheel bought. On the game's own wheels, with a mod's rims in the shop, and with a rim on the car whose mod was removed. After every list, nothing of it may be left in the scripts' lookup cache (`dead_answers()`). | Reports issue 122: a crash among the makers' wheels, a wheel's tile running the script of a tile that was gone |

When a test is a release's hotfix, its docstring names the bug, and it was seen to fail on the release
before the fix.

## Running

Needs a built `gt4pc.exe` (`linux/build.sh`, or `build64.cmd` on Windows), your GT4 disc image and, for
the Spec II rows, your Spec II 1.10 image. Wine or Proton on Linux, as for `tests/automation`.

```bash
tools/dev test regression                  # every test, two games at once, on a copy of the build
tools/dev test test_sunday_cup             # one file's six
tools/dev test regression -k ztune_new     # those with this in their name
```

The exe and the images are found as [docs/DEVELOPING.md](../../docs/DEVELOPING.md) says (`GT4_EXE`, `GT4_DISC`,
`GT4_SPECII_IMAGE` name others). One test after another, in one process:

```bash
python3 -m unittest discover -s tests/regression -v           # every test, about 30 minutes
python3 tests/regression/test_sunday_cup.py -v                 # one test's six, about 10 minutes
python3 tests/regression/test_sunday_cup.py -v -k ztune_new    # one
GT4_REGRESSION_VERBOSE=1 python3 tests/regression/test_sunday_cup.py -v -k original_existing  # each button
```

Every scenario boots its own game (hidden window, menus at 12x speed, races at 16x; `GT4_TEST_SPEED=3` slows the menus
down to look at them). Screenshots of each
step land in `build/regression/<scenario>/`; a failed one adds `diagnostics.json` (UI, race and log state
from `tools/gt4_auto.py`), `steps.txt` (each button pressed) and `gt4.log`. A crash fails with the screens
before it and the crash lines of `gt4.log`; `tools/addr2func.py` names the addresses.

## Writing one

Write it in `tests/regression/test_<journey>.py`, one method per row of the matrix calling a shared
scenario function `(test, variant, save)`, as `test_sunday_cup.py` does (`sunday_cup_scenario`). Drive
the game with `gtmode.GTModeSession`:

- `boot_to_map()`: start to the GT Mode map, through a new save's setup when the card is empty.
- `move_focus_to(name)`: the d-pad to a widget by name (map icons: `BeginnerHall`, `UsedCarAsia`, `Home`,
  `GTAuto`, `License`, ... ; the whole tree: `GT4Client.get_ui_state()`).
- `open_map_icon(icon, page)`, `back_to_map()`, `buy_used_car()`, `visit_used_car_lot(lot)`,
  `open_quick_menu()`, `quick_menu_dealer()`, `close_quick_menu()`, `enter_sunday_cup()`, `run_race(win=...)`,
  `prize_screen()`, `leave_event_to_map()`; `existing_save_card()` for the existing-save rows.
- `wait(seconds)`, never `time.sleep`: it, `settle` and `look()` count on the game's own clock (`PACE`, 3 game seconds in
  one), so that a test does the same at any speed and on any computer. While a tap goes down and up the game
  runs at 1.6x (a button takes the computer's time to get through to it). A screenshot of a race that stands (`pause`,
  `step`) is of where it stands.
- `dead_answers()`: what the menus' scripts still remember of widgets that are gone; empty, or the next list made on the
  page may run the old one's scripts. For any page of ours that makes a list anew.
- `press(button)`, `wait_page(page, focus=...)`, `look()` (stay on a screen as a player would: some
  crashes only come a moment after a screen opens), `screenshot(label)`.

Play it as a player: the pad, never `focus_widget` or `write_mem` shortcuts, so the test goes where a player
goes. Find a screen's page and widget names by playing it once with `GT4_REGRESSION_VERBOSE=1` or with
`tools/gt4_auto.py --port <port> ...` on a running game. Assert what the player would see (the page, the
focused button, a race result), and check the test fails without your fix before calling it a regression
test.
