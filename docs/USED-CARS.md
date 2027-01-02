# Z-tune: random used car lots

Agreed with the user 2026-12-21. Z-tune only (feature `random_lots`): plain GT4 keeps its fixed lots.

## Stock

- Each save gets its own mix. The mix is fixed per save and in-game week: reloading shows the same cars, so no reload fishing.
- Stock still changes each in-game week, as now. A car you pass on is gone next week.
- Each lot keeps its era (to 1989, 1990 to 1995, from 1996). Which of that era's cars appear is random.
- Each lot shows the same number of cars per week as GT4 does now.
- Rare finds: cars are weighted by price, so expensive and special cars appear less often. The rarest get a red **RARE** badge in their row.
- All saves switch over from their next visit. Cars already bought don't change.

## Each car

- **Colour:** any of the car's own paints.
- **Mileage:** random. Higher mileage lowers the price a little.
- **Engine condition:** high-mileage cars may need an oil change or have lost some power (fits the builder's Lemons class).
- **Price swing:** each car's price moves a few per cent either way.

## Upgrades

- About 1 car in 8 comes with upgrades (1 in 4 at first; lowered 2026-12-21 for balance testing). Of those, most have 1 or 2 parts, a few have 3 to 5, and rarely one is fully built.
- Parts that can come fitted:
  - Engine and turbo: tuning stages, turbo kits, intake, exhaust, ECU, port polish.
  - Chassis: suspension, brakes, LSD, transmission, clutch, flywheel, driveshaft.
  - Body: weight reduction, body rigidity. (No wings: GT4 has no wing part to fit.)
- Never tyres (event rules), and no maintenance-only "upgrades".
- Only parts the car can really take: GT4's own parts tables decide what each car can have.
- **Premium:** a share of the car's own price by what the parts do for it: half its power gain in percent plus 3% a part, at most 90% (30% until a user balance pass the same day), and never more than a fifth of the parts' shop price, so a tuned car is always a better deal than fitting the parts yourself. (Until 2026-12-21 it was a fifth of the parts' price, which made cheap cars with a big turbo cost more than they were worth.)
- **Shown before buying:** an orange **TUNED** badge in the car's row of the list (a red **RARE** one for rare cars), and a **Parts** button by Purchase and Description on the car's page, which brings up a clipboard: the dealer's printed sheet with the car's power and weight, stock and as sold, and every part a lot's car can come with, the fitted ones ticked and their grade written in pen. The button again, Back or Purchase puts it away.

## How it works

- **The card's number:** `usedcars.ini` beside the card's saves (`hal::CardRoot()`, hidden from the game), made on the first visit (`src/hal/used_lots.cpp`). Delete it for another mix.
- **Stock:** the week's list file (`usedcar/US_used%04d.adc`) is rewritten as it loads (`RandomUsedCars` in `src/hal/vspec_script.cpp`). Each lot's pool is every car its 100 disc lists name (plus Z-tune's extra older cars); a weighted draw by the card's number and the true week (past the 100th, `gt4_used_week`) favours cheaper cars. The dearest tenth of each pool are Rare. The car count and the colour lists stay, so the save's "sold" marks still line up.
- **Each car:** `MCarGarage::makeUsed` is overridden (`src/game/override/gamedata/unit_0013B5F8/MCarGarage__makeUsed.cpp`): a paint and mileage from the card's number, 1 in 7 a hard life (half as far again and 15,000 to 40,000 km, with the wear; past 100,000 km a lot's car costs 30 % of its price new, down to 20 % at 200,000 km, where GT4's own table says 10 %), then the parts, then a price swing of up to 6 %. What it did is noted by model and odometer (`src/game/runtime/used_lots.c`).
- **Price:** `func_00441128` (getUsedPrice, used by the list, the page and the purchase) adds the swing and the premium (`used_premium` in `src/game/runtime/used_lots.c`), rounded to hundreds; the log has a line for each tuned car's price.
- **Buying:** the garage keeps a record of model, paint and mileage only, and builds the car from it when you first get in. `MGarage::addUsedCar` hands the parts to the card's `usedcars.ini` (`[bought]`, by garage slot and model), and `func_00435568` (the build) fits them and clears the line. So "No" to "Get in this car now?" and a restart still keep them. From then on the car is kept whole, like one tuned at a shop.
- **Tags and parts list:** script patches show each row's RARE and TUNED badges (`UsedTagsLayout`, `UsedLotTags`, by `"@usedrare"` and `"@usedtuned"`) and a Parts button to the showroom (`UsedPartsLayout`, `UsedLotParts`): set_car_desc shows it for a tuned car, with `"@usedparts"` as its text, and moves Purchase and Description over so the three stay centred; it slides the clipboard up (`PartsSheet`, `PartsClipboard`). The board, its print and the tick are drawn by `tools/parts_sheet.py` (`src/hal/parts_sheet.h`), in two halves: a picture 1024 wide overruns the page's texture memory and crashes. The pen's words come from `"@synth", "parts:..."` (`hal::UsedLotsSheet`), with the grades as GT4's shop names them; `GT4_PARTS_TEST=1` fills every line. Without its pictures the button opens Description's window with the parts one a line, as it did at first. The button's picture, a piston on its rod, is drawn by `tools/parts_icon.py` (`assets/parts_icon.png`, `src/hal/parts_icon.h`) and put in the showrooms' pack. Stock power is the list's (the catalogue's, which parts don't change); tuned power is that times the gain the parts give the car as it is (`updateCurrentStatus` before and after fitting, worn engine and all); weight is the car's before and after.
- **Rygar Edition's one page** for the three lots (`src/hal/rygar/dealer.cpp`) makes the cars the same way and has the two badges on its cards. A tuned car's card gives its power and torque as sold (`"@usedpower"`, `"@usedtorque"`: `gt4_used_spec`), the power being the clipboard's; the rpm stay the catalogue's, as GT4's garage has them.
- **Old saves:** sold marks are kept by place, so in the week a save switches over, a mark may sit on a different car than the one bought. Only that week.

## Debug panel (for testing and balance)

With `debug_panel = true` in gt4.ini (or `GT4_DEBUG_PANEL=1`), F8 opens a panel at the right of the picture. Click its
buttons with the mouse:

- **+100,000 Cr / +1,000,000 Cr:** adds credits through the game's own add (capped at 99,999,999).
- **Next day / Next week:** passes days through the game's own empty day, so the diary keeps a record for each. A week
  on gives the used lots new stock.
- **New used car mix:** gives the card a new number in `usedcars.ini`, so its lots show another mix. Leave and re-enter
  the lot to see it.
- **Tuned used cars:** cycles all, 1 in 2, 1 in 4, 1 in 8 (the default), 1 in 16, for this session only.
- **Gold race (cursor):** golds the single race under the cursor on an event's race page (`EventCourseRoot`) and awards its 1st-place prize credits immediately.
- **Gold championship (cursor):** golds every race and the overall championship under the cursor (on `EventHallRoot` or `EventCourseRoot`), awarding all race prizes, the championship bonus, and any entitled prize car immediately via `PresentRoot`.
- **Gold event (cursor):** golds the whole event under the cursor (single-race series or championship), awarding all race credits and any entitled prize car immediately via `PresentRoot`.
- **Gold license test (cursor):** golds the single license test under the cursor on `LicenseDetailRoot` and triggers any newly earned license prizes immediately.
- **Gold whole license (cursor):** golds all 16 tests of the license category under the cursor (on `LicenseRoot` or `LicenseDetailRoot`), awarding the license certificate and bronze/silver/gold prize cars immediately via `PresentRoot`.
- **Close (F8).**

The top line shows the game's credits and day. The buttons only leave requests (`src/hal/debug_panel.cpp`); the game
takes them the next time a page reads the credits or a lot its week (`gt4_debug_game_tick` in
`src/game/runtime/used_lots.c`), so the top bar changes on the next page. Clicks on the panel don't reach the game.

## Tests (2026-12-21, 64-bit build, copies of the user's card)

- Same card, same week: the same list on every run. Another card number: another list. Week roll-over: a new list.
- Rare and Tuned tags show; the Parts button lists the five parts the log fitted.
- A tuned car bought at its listed price keeps its parts: with "Yes, get in", and with "No", a restart, then Get In from the garage (Car Settings shows them).
- Z-tune's `random_lots` off: GT4's own lots, prices and no tags.
- Race check passes with default settings and with Z-tune on.

## Test plan (as agreed)

- Two saves show different stock in the same week. One save shows the same stock after a reload.
- Week roll-over changes the stock.
- Rare and Tuned tags show. The parts list matches what the garage shows after buying.
- Price = base +/- swing, minus mileage, plus the premium.
- A bought tuned car races with its parts. A tyre rule event still refuses or accepts it on its tyres alone.
- Z-tune off: GT4's own lots.
- Race check.
