# Championship Builder (design, 2026-12-18)

A GT Mode page for making your own championship: a list of courses, entry rules for the cars, and a field of rivals the
game picks to match your car. Agreed with the user in an interview on 2026-12-18. Not built yet.

## Where it lives

- Its own icon on the World Map, next to the Event Synthesizer at the top right, opening its own full page.
  The icon is a trophy (the Synthesizer's a mixing desk), white with one accent colour as the map's own are, 3D models of ours by tools/map_models.py; without them, the
  game's halls. To add one: a function there, a `MapIcon` and a `MapFace` in src/hal/vspec_script.cpp.
- Built from the game's own windows and pictures (the Synthesizer's popup pieces and drop-downs), never hand-drawn UI.
- The co-op lobby is the model for the page's layout: a list on one side, settings on the other.

## Building a championship

**Rounds (courses)**, all three ways:
- Pick each round from the course list, including reverse layouts and variants.
- Random fill: ask for N rounds, optionally only circuits, only city courses or only rally stages.
- Ready-made themes, one press each (e.g. Japanese circuits, European classics, street courses).

**Season settings with per-round overrides**: laps, start type (as in Options, rolling, standing) and difficulty are set
once; any round can change its own laps or start type.

**Entry rules** (all of them, any mix):
- Era: a range of car years.
- Makers or country: one maker, a list of makers, or a country.
- Power and weight: max hp, min weight, power-to-weight cap.
- Drivetrain, aspiration, tyres.

## The field

- Up to the Extended Grid option's size. You race a car from your garage that fits the rules.
- You may change car between rounds, to any garage car that fits.
- Rivals are picked once at the start and race every round, so the points table means something.
- Picked by power-to-weight and difficulty, as the Synthesizer does.
- **Rival tuning is an option:** stock cars only, or rivals tuned (power and weight) to sit near your car.
- **Too few matching cars:** the rules are loosened for rivals only, closest by year, then power; the page warns you
  before the season starts.

## Points and rewards

- GT4's own championship points table.
- Prize money per race and a season bonus, scaled by length and difficulty like the Synthesizer's prizes.
- A prize car at the end of the season, picked by the game to fit the championship's rules.

## Saving

- Each championship is a file in the events folder, in the mod events format, so it can be replayed, edited by hand or
  shared. Results are kept outside the save, as mod events' are.

## Built on

- Mod events' championships (events/*.ini, branch mod-events, merged into vspec) for the series, rounds and standings.
- The Event Synthesizer (src/hal/vspec_synth.cpp) for rival picking, prizes, start type and the race row.
- The Extended Grid (grid-cars) for fields over 6.

## Open questions for the build

- How GT4's championship result screens behave with fields over 6 and changing cars between rounds.
- Where the car list's year, country, drivetrain and aspiration live for the entry-rule filters.
- How many rows the page needs, and whether it splits into a rounds page and a rules page.

## Built so far (2026-12-18, branch vspec)

- **Screen:** a whole page in the game's option-page look (backdrop, heading, rounded panes, drop-downs, tooltip strip),
  opened from its own World Map place under the Event Synthesizer. Panes: Rounds (Season, Theme, Rounds, a course per
  round), Entry Rules (Event type, Years, Maker, Country, Power, Drivetrain, Aspiration), Races (Format, Laps,
  Difficulty, Start type). Continue and New Season sit in the heading's bar with the prize line under them.
- **Format:** Championship (GT4's points, the season's bonus of half a win per round) or Single events (each race on its
  own, as the career's halls lay them out, at 70% of a championship race's prize, no bonus; every one
  of them won gives the season's prize car).
- **Layout (after GT4's event pages):** a dark strip under the heading with the season's summary and prize; the
  Calendar on the left, a 30-high row a round with its number, its course's logo and its course; on the right the
  class's own GT4 event flyer (piece/event_flyer, Flyer() in vspec_champ.cpp) with its rules over the foot, an Entry
  Rules... button, and the Season pane (season, theme, rounds, format, laps, difficulty, start type). The entry rules
  are a popup of the Arcade settings popup's look (page ChampRules) over the dimmed page.
- **Look and motion:** behind it one of GT4's Photo Lab photographs (piece/labo_bg, the lighter nine, a class each:
  "cb:photo"), lifted with a white wash, under smoked-glass panels; course logos sit on light cards. The page opens and
  closes with GT4's own page change (start_page, as the map's places do); the Calendar and Side groups slide in with
  MMoveActor, and the Entry Rules popup slides up from the foot as the Vspec car descriptions do. MMoveActor wants
  floats: an int argument crashes it.
- **Rounds on GT4's course screen:** a round is a button (the drop-down's bar) that opens CourseEntryRoot, the page
  the map's World Circuits / Original Circuits / City Courses places open, for the group with the round's course in it
  (menu stack ChampRound, group). Inserts there: start_course_menu starts on the round's course, the carousel's
  onActivate sends the pick back (cb:setcourse) and opens the builder again, onCancel goes back, L2/R2 change the
  group (L1/R1 are the carousel's own page jumps). R1 on a round draws it at random.
- **Classes in categories:** a Category row (Open, Power, Weight, Drivetrain, Engine, Country, Era, Body Style, Special)
  narrows the Class row to its own classes. Each round shows its course's logo (piece/crs_logo from the disc), a summary
  line under the heading says what the season is, and the event page is headed by the class's short name.
- **Event types (46):** open; under 100/150/200/250/300/400 PS; supercars; light and heavy cars; FF/FR/MR/RR/4WD; turbo,
  NA, supercharged; Japanese, American, British, German, French, Italian, European cars; Australian muscle; before 1970,
  1970s-2000s; Japanese 90s heroes; kei cars, hot hatches, saloons, wagons, open-top cars, muscle cars,
  trucks and SUVs, pickup trucks, vans and boxy cars, concept cars, rally cars; road cars only, race cars only; Lemons.
  Bodies and concepts come from our own lists by car name (BodyOf in vspec_champ.cpp). Where GT4's race row can ask a
  rule (years, drivetrain, NA/turbo, country) it is set there too, so GT4 checks the car you change to between rounds.
- **Lemons:** your car needs 50,000 km or more on the odometer (as the garage shows it) and oil no fresher than 0.8 of
  its life (GT4 takes power off as oil ages). Rivals are road cars, picked about 8% slower to stand for their fresh
  engines.
- **Saved seasons:** eight, in champ/season1..8.ini beside the cards (choices, the season begun, its rivals and its race
  results); champ.ini says which is in use. Changing the Season row puts the last one's results away and brings the
  new one's back. Continue goes on with the saved season, if the car you are in now keeps the rules it was begun with (`cb:resume`; the season keeps its own maker and power limits too), and so does every entry from the menus (`BuilderRules`, at checkEntryTire: `cb:racewhy`); New Season picks new rivals and clears its results.
- **Rows:** a championship (2 to 10 rounds) and a series of single events for each count: 117 RACE rows. RACE is
  written back packed (PackTable in vspec.cpp), 26 KB with all of them, so the game's heap is not crowded.
- **Custom Events page:** behind a series of single events' page is a photo of the course pointed at, fading to the
  next as the cursor moves (GT4's grey flag before). The photos are ours, taken in the game (`assets/courses`, one PNG a
  course, 640x438: bigger ones crashed the menus). `src/hal/course_photos.cpp` makes them into the game's pictures at
  the start and serves them as `piece/course_photo/<course>.img`; reversed and 24 hours' courses use the forward one's,
  and a course without one keeps what is up. The map top left is the disc's own (piece/crs_map). `tools/course_photos.py` makes the PNGs from screenshots.

Not done yet: per-round laps and start overrides, the rival tuning option, the season's prize car, names of your own for
saved seasons, tyre rules, our own rules (maker, power, body, Lemons) checked when you change car between rounds, and a
warning before the season starts when rivals come from outside the rules. A championship left halfway resumes only
while it is GT4's one suspended championship: starting another championship ends it, as in GT4 itself.

## Next (interview, 2026-12-19)

In the order to build them:

1. **Prize car choice.** DONE. New Season draws cars that keep the rules from the dearest third (one; two from driver
   level 10; three from 20). The Season box's Prize row picks one. Back from the season's last race with the title won,
   GT4's own prize page (PresentRoot) gives it: the GT Mode project's onLoad adds -1 to the prizes won, PresentRoot::play
   shows -1 itself through CarPane's get_car (kind "vspec", so no event of GT4's is looked up), and the season marks it
   given. Won = the championship's record word holds 1st, or every single event's does (its
   place is at bit 12 of the word, a round's at bit 8: `PlaceOf`). The Seasons page then says Won. (That page: the eight slots as a list, the chosen one beside it with its tracks, prize car, progress and its Continue and Delete buttons; right goes to the buttons, left or Back to the list; R2 on the list deletes too.) GT4_CB_PRIZE_WON=1 forces it, for tests; GT4_CB_WIN_PLACE=3 has 3rd count as a win.
2. **Ready-made series.** Shipped seasons to start from on the Seasons page: maker cups (one-make series, e.g. an MX-5
   cup, a Type R cup, a Porsche cup) and era tours (60s classics, 80s turbo era, 90s JDM, 2000s supercars), each on
   fitting courses.
3. **Season names.** Typed with GT4's own name-entry screen (works with a pad), shown on the season's card in place of
   the class name.
4. **Tuning shop discounts.** XP levels also take a little off parts for your most-raced maker, growing with level,
   alongside the car discounts.
5. **Co-op seasons.** The host builds or picks a season; everyone in the co-op lobby races its rounds in their own
   garage cars, with shared standings. Needs the coop branch.

Decided against for now: rivals improving through a season or rival personalities (rival pace stays as Difficulty
sets it), season codes, real-world-inspired and joke series, unlockable classes, and a records and rank page.
Not answered: rival names and standings, endurance finales, reverse grids and weather picks.
