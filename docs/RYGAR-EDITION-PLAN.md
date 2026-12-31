# Rygar Edition: integration plan

Written 2026-12-21. Status: **built. Off until the player turns it on** (decided 2026-12-22). What only a person can judge is still open: section 9. It brings version 1.3.3 of the PS2 mod *Gran Turismo 4 Rygar
Edition* into the port as a first-party mod, with the track limits and lights its author made afterwards, and gives the port the mod interface it needs for that.

How to read it: sections 1 to 3 are for everyone, 4 and 5 for whoever builds it, 6 for the screens, 7 to 9 for the order of
work, tests and release. Section 10 lists what is still open.

Three kinds of statement are kept apart:

- **Decided**: the mod's author chose it (section 2).
- **Measured**: read from the code, the user's own disc images, or a comparison of the two executables.
- **Proposed**: a suggestion of this plan. It holds until somebody objects.

## 1. Summary

- The mod is **rebuilt on retail GT4 (SCUS-97328 1.01)**, not on the old Spec II executable. It works with Z-tune on or off.
- Rules and menus fit well: nearly every engine point the PS2 mod hooks has a retail counterpart (appendix A).
- **Weather and night are a new renderer feature.** Roughly 11,500 lines of the mod's native code are PS2 drawing and memory
  work and are not carried over. Roughly 3,300 lines are rules (weather planner, grip, qualifying, disqualification,
  penalties, Circuit Experience) and can be adapted.
- The port has no mod interface: Z-tune is compiled in, and 44 game files call its functions by name. That interface is
  the first thing to build.
- Everything ships in **one release, with no public beta**.

## 2. Decisions

All 53 were made by the mod's author on 2026-12-21.

### Project

| # | Topic | Decision |
|---|---|---|
| 1 | Menus | Rebuilt clean-room, from behaviour and documentation, without the mod's existing scripts |
| 2 | Maintainer | zer0ducksgiven has agreed to first-party inclusion (reported by the author) |
| 3 | Cups missing from the retail disc | Start rules apply only where the cup exists; the launcher says which need a Spec II image |
| 4 | Weather | Ships together with everything else |
| 5 | Medal times | Check the 25 timed circuits, lock the other 24 |
| 6 | Z-tune | Independent: each has its own switch |
| 7 | First-time default | Off, for new players and for those who update; turned on, it is the full edition (2026-12-22; before: on) |
| 8 | Licence | The author's own work may be used under MIT. Permission given by the author, the mod's only developer |
| 9 | Name | Rygar Edition |
| 10 | Launcher | Inside the Mods tab |
| 11 | Mod system for others | Data mods with switches. Menu patches and native code stay internal |
| 12 | Existing careers | Just work, from the next race |
| 35 | Testing | Straight to release, no beta |
| 36 | PS2 version | Frozen at 1.3.3, fixes only |
| 49 | Work after 1.3.3 | The track limits and the lights and lamps added by hand in December 2026 are included |

### Rules and gameplay

| # | Topic | Decision |
|---|---|---|
| 13 | Extended Grid | Every feature supports up to 64 cars |
| 14 | Start type option | The player's explicit choice beats the cup rules |
| 15 | Circuit Experience cars not on the disc | Closest retail cars, approved by the author |
| 16 | Adjustable values | Penalty length, disqualification force, payout multiplier, weather frequency |
| 33 | Rivals | Never penalised or disqualified |
| 37 | Payouts | x1.5 in all seven race halls (the one addition beyond 1.3.3) |
| 38 | Tyres in the wet | Same grip loss for every type, except snow tyres (5.11) |
| 39 | Settings changed mid-championship | Apply from the next championship |
| 40 | Circuit Experience ghost | The player's own best lap, optional |
| 41 | Headlights | Automatic, for every car; weaker the dirtier the car is, down to 30 % |
| 48 | Circuit Experience retry | Hold a button for an instant restart; also in the pause menu |
| 50 | Four wheels out | 5 s once, and again only after a wheel has come back in. A wheel in the air keeps the side it had on the ground |
| 51 | Replacement cars | The three in 5.9 are approved |
| 52 | Slider ranges | Penalty 1 to 10 s, disqualification 4 to 12 g, payouts x1.0 to x3.0, weather from none to twice the normal odds |

### Interface

| # | Topic | Decision |
|---|---|---|
| 17 | Event page | A row of rule icons with tooltips |
| 18 | Qualifying | Qualifying or Race from last, then Race from the earned position |
| 19 | Used car dealer | The three map icons stay, all open the unified dealer |
| 20 | Circuit Experience | Its own World Map icon (a 3D model in the map's manner, as Z-tune's: `src/hal/map_icon.h`, `tools/map_models.py`) |
| 21 | Penalties | GT4's message plus the reason |
| 22 | Forecast | Before the race only, nothing on the race HUD |
| 23 | Disqualification | The 1.3.3 sequence plus the measured impact and the limit |
| 24 | Circuit Experience results | Cursor on Next after a new medal, otherwise on Retry |
| 25 | Settings | In the launcher and in the game |
| 26 | Languages | English first |
| 27 | Artwork | Vector icons drawn by code, approved by the author |
| 29 | Launcher options page | Grouped list, each slider under its feature |
| 30 | Dealer layout | Two cards per row, as in 1.3.3 |
| 31 | Circuit Experience hall | Grouped by licence, locked circuits dimmed in place |
| 34 | A feature that can't be applied | Marked "Not applied" in the launcher, with the reason |
| 43 | Dealer filters | Kept until the player leaves the dealer |
| 44 | Introduction | One-time tips as each feature first appears |

### Weather presentation

| # | Topic | Decision |
|---|---|---|
| 28 | Look | Follows the graphics preset |
| 32 | Arcade | The player can choose time and weather, both Random by default |
| 42 | Night and rain | Realistic (dark) by default, with a brightness setting |
| 45 | Storm sound | Generated by code; wet-tyre noise from the player's disc |
| 46 | Performance | A Low, Medium or High weather quality setting |
| 47 | Menu backdrops | Pre-race and post-race menus show the race's own time and weather |
| 53 | Trackside lights | The author's light records light the road, scenery and cars at night |

## 3. Ground rules

**Sources**
- The mod's Adhoc scripts derive from OpenAdhoc (GPL-3) and this project is MIT, so **no Adhoc file is copied, and no AI
  reads the mod's `.ad` files, Spec II's source or OpenAdhoc** ([VSPEC-PLAN.md](VSPEC-PLAN.md), ground rules).
- Menus are written from: this plan, the mod's documentation, its public feature list, and screenshots or videos from the author.
- The author's own native C, generators and data may be adapted under MIT (decision 8). Each file taken is recorded in
  appendix B with its origin. Anything from GT4Hooks is excluded.
- The mod's repository needs no licence file: decision 8 is the record of the permission. What is copied from it becomes part of
  this repository, under its MIT licence.

**Content**
- Nothing derived from the disc is shipped. Automatic road maps, weather profiles, lamp models and car pictures are made on the
  player's machine from their own disc and cached, as `mod_cache` already does for car mods.
- The author's own annotations are shipped: which triangles are road (numbers and a check value, no geometry), and the position,
  colour and direction of each light.
- Every icon and sound has its source written down.

**Fidelity**
- With Rygar Edition off, the game behaves exactly as it does without it. This is tested, not assumed.
- The 1.3.3 behaviour is the reference. A deliberate difference is listed in this file.

## 4. The mod interface

### 4.1 One registry

Z-tune's features ([vspec_features.h](../src/hal/vspec_features.h)) and its patch table (`kPatches` in
[vspec_script.cpp](../src/hal/vspec_script.cpp)) are generalised into a registry of **modules**. Z-tune becomes the first
module and Rygar Edition the second.

```cpp
struct Feature
{
    const char *key, *group, *name, *about;
    const char *needs;      // keys that must be on
    When applies;           // Now, NextRace, NextStart
};
struct Module
{
    const char *id, *name, *author, *version;
    std::span<const Feature> features;
    std::span<const Option> options;      // sliders and choices, with range, step and default
    std::span<const ScriptPatch> patches; // file, what, apply, feature
    void (*tables)(TableEdits&);          // ordered row edits
    const RaceHooks* race;                // 4.3
    const SceneHooks* scene;              // 4.6
};
```

- **Z-tune is not rewritten.** Step 1 puts its two tables behind the registry with no change in behaviour. Its direct calls
  move only where Rygar Edition needs the same point.
- `gt4.ini` keys of Z-tune (`vspec`, `evo_off`) keep working.
- The launcher's list is generated from the registry, as `tools/evo_features.py` does today, with its `--check`.

### 4.2 Interfaces

| Interface | What it gives a module | Exists today |
|---|---|---|
| Settings schema | One definition used by the launcher, the in-game page, `gt4.ini` and the tests | Three separate lists |
| Table edits | Ordered changes to race and car rows | Yes, in [vspec.cpp](../src/hal/vspec.cpp) and [data_patches.cpp](../src/hal/data_patches.cpp) |
| Script and layout patches | Edits to GT4's menus as they are read | Yes, Z-tune only |
| Script commands | Menu scripts asking native code for data, `@rygar ...` | Yes, by name per feature |
| Event identity | What a race is, whatever its code | No |
| Race lifecycle | Setup, grid, start, lap, finish, results, replay | No |
| Ticks | Game frame and physics tick, separately | No |
| Arbiters | One owner for start type, grid order, laps, payout | No |
| Wheel grip | A factor per wheel | No |
| Scene | Time, weather, lights, draw labels, passes | No |
| Module storage | Data beside the memory card | Yes, one file per feature |
| Status | Which features were applied, and why not | Log lines only |

### 4.3 Race lifecycle

| Event | Where in retail |
|---|---|
| Event entered, retried, left | [func_00113B48](../src/game/override/startup/unit_00101400/func_00113B48.cpp) (single), [func_00118EF0](../src/game/override/startup/unit_00101400/func_00118EF0.cpp) (championship) |
| Race set up, grid placed | [DynamicsConductor__initialize](../src/game/override/race/DynamicsConductor_DynamicsConductorBattle2P/DynamicsConductor__initialize.cpp), [func_00363B10](../src/game/override/race/unit_0034E9A0/func_00363B10.cpp) |
| Course loaded | `func_003E4DD0`, called by [RacePS2Base__initialize](../src/game/override/race/RaceBGMPS2_RacePS2Base/RacePS2Base__initialize.cpp) |
| Game frame, physics tick | [func_0034DB30](../src/game/override/race/DynamicsConductor_DynamicsConductorBattle2P/func_0034DB30.cpp) |
| Order of the cars | [ComputeStandings](../src/game/override/race/unit_00364818/DynamicsConductor__ComputeStandings.cpp) |
| Replay saved, loaded | `gt4port_replay_rate_save` and `_load`, in func_0034DB30.cpp |

**Frames and ticks are different events.** Physics runs at 360 Hz by default, and rivals may run fewer ticks on big grids
([PHYSICS-360HZ.md](PHYSICS-360HZ.md)). Timers, the disqualification window and grip age count **game frames**. Only the
grip factor itself is applied on every tick.

### 4.4 Arbiters

Where several parties want to set the same thing, one function decides, in this order (first match wins):

| Value | Order |
|---|---|
| Start type | Replay's own → course that cannot roll → player's option → a race's own setting (mod event, Builder, Synthesizer) → Rygar Edition's cup rule → the course |
| Grid order | Replay's own → B-Spec last → qualifying result → GT4's own |
| Laps | GT4's or Spec II's row → shorter races → lap multiplier. Weather is planned from the result |
| Payout | Row → Z-tune's and Spec II's edits → Rygar Edition's multiplier, computed when paid |
| Used car stock and prices | GT4 → Z-tune. The dealer only presents them |

The launcher and the event page show the **result** of the arbiter, never a rule that has been overridden.

### 4.5 Event identity

The PS2 mod recognises events by the start of their label (`am_`, `pr_`, ...). That fails here: Spec II's events come in under
codes of ours (`..._zzs2...`), and mod events and the Championship Builder have their own.

`EventInfo` answers: hall, series, round and number of rounds, licence, origin (GT4, Spec II, mod event, Synthesizer,
Builder, Arcade, Circuit Experience), Spec II's name if it has one, and whether it is rally or a one-make cup.
[vspec.h](../src/hal/vspec.h) already keeps Spec II's name (`theirs`) for the events it adds.

Scope of each rule. 1.3.3 had no races like those of the Synthesizers and the mod events; the rules for them are this port's:

| Races | Qualifying | Penalties, disqualification | Payout | Weather |
|---|---|---|---|---|
| Beginner, Professional, Extreme, Endurance | Yes | Yes | Yes | Yes |
| Japanese, American, European | Yes | Yes | Yes | Yes |
| One-make cups | No | Yes | No | By licence; time only without one |
| Rally | No | GT4's own | No | No |
| Arcade single race | No | Yes | No | Player's choice, Random by default |
| Event Synthesizer | Yes, on tarmac | Yes | Yes | Random date |
| Championship Synthesizer | Yes, on tarmac | Yes | Yes | Yes |
| Mod events | Off unless the event asks | Yes | No | Yes |
| Licences, missions, two players | No | No | No | No |

The Synthesizers' races have no session on dirt, snow or the drag strip (`gt4_rygar_qualify_on`), and their pages name the credits
as they are paid.

### 4.6 Scene

See section 5.8. In short: labels on draws, an environment state per frame, a light list, and passes at fixed places.

### 4.7 Storage

- One file per memory card, beside it: `rygar.ini` at `hal::CardRoot()`, as Z-tune's `xp.ini` and `modevents.ini`.
  **GT4's save is never touched**, so a save always works without the mod.
- It holds: Circuit Experience times, medals and paid rewards, the running championship's rules, and tips already shown.
- **It is written when GT4 saves.** Credits and prize cars live in GT4's save. If medals were stored at once and the player
  quit without saving, they would lose the credits for good, or be paid twice. Rewards stay pending until GT4 saves.
- Ghosts are separate files with their physics rate in them.
- A damaged file is set aside and reported, never silently replaced.

### 4.8 Replays

The replay header has room at +0xC8 to +0x147. Three port tags use it up to +0xF7, which leaves 80 bytes. Rygar Edition's
tag holds: magic, version, weather plan version, seed, date, start time, weather frequency, and a check value.

The weather table itself does not fit, so it is **computed again from the seed**. The planner is therefore versioned: a
change to it gets a new number, and old versions stay in the code (`OldWays` in [test_rules_unit.cpp](../tests/rygar/test_rules_unit.cpp) keeps
them to the last bit). The ground of version 5 is not in the replay either: it is worked out from the seed in fixed steps, whatever the frame rate, and from where the cars
have been, which the replay has.

**A trial's replay** is a licence test's to GT4, which names it by a mode and a small number. Trials have numbers of their own
there (100 the full lap, 101 on the sectors), so the analyzer, the memory card's pages and Replay Theater say "Sector 1". With
the edition off the file still shows, by its name, and plays without a fault, but not from the trial's rolling start: the car's
way is then not quite the one driven.

### 4.9 Data mods for everyone

`mod.ini` gains switches and options. Data only, nothing executes.

```ini
name = Longer Sundays
author = Someone
version = 1.0
format = 2

[feature:laps]
name = Longer races
about = Sunday Cup races run twice their laps
default = on
patches = laps.ini        ; the format of patches/*.ini

[feature:events]
name = Two new cups
events = events           ; the format of events/*.ini

[option:bonus]
name = Prize money
feature = laps
choices = 100%, 150%, 200%
default = 100%

[conflicts]
mods = Shorter Sundays
```

- Builds on what exists: table patches and mod events, which today live only in their own folders and are left out of mods.
- `format` is required for the new parts. A mod without it behaves as it does today.
- Menu patches, native code and scene passes are not offered.
- The player's choices are kept outside the mod's folder, so an update does not reset them.
- Built: `src/hal/mod_switches.h` (what a mod.ini says), `src/hal/data_mods.cpp` (the game's side),
  `launcher/GT4Launcher/ModSwitches.cs` (the launcher's). In a feature's files `{bonus}` is what the player picked. The
  choices are in `mods_options.ini` beside gt4.ini. The mod above is `docs/sample-mod`; the guide is docs/MODS.md.

## 5. Features

Size is relative: S, M, L, XL. Sizes are proposed estimates, not measurements.

### 5.1 Payouts (S)

- 1st to 3rd x1.5, 4th to 6th nothing, championship bonus x1.5, in the seven halls.
- **Computed when paid, not written into the race table.** The table's fields are signed 16-bit in units of 100 Cr. Formula GT
  overflows them at x1.5. The PS2 mod left its bonus alone for that reason; here 3,000,000 Cr. becomes 4,500,000 Cr.
- Rounded half up to 100 Cr, as in 1.3.3 (500 becomes 800).
- One function serves the event page, the prize screen and the payment, so they cannot disagree.
- With the feature on, positions past 3rd pay nothing at any multiplier.
- **Found in retail.** One function turns a finishing place into credits, `func_004475A8` (race row, place). The event page's script
  method (`MRaceData__getPrize`), single races (`func_00114498`), championship rounds (`func_00119CB8`) and one more result path
  (`func_0011C328`) all call it. The championship bonus is read twice: by
  `MRaceData__getPrizeGC` for the event page, and by `func_00119F28` when the last round ends, which works out what the champion
  is paid. The second is recompiled code, changed by `src/game/recomp_patches.txt`; both ask `gt4_rygar_bonus`.
- Range x1.0 to x3.0 in steps of 0.1.

### 5.2 No tyre wear or fuel use in Beginner (S)

- Tyres: the race row's fields 0x6B to 0x73 are how they heat and wear, and the first of them at zero means not at all.
- Fuel: it is in no row. GT4 sets the same use for every race that is no arcade race (`func_0035E108`, race parameters
  +0x4C), so that is what has to be zero. Both are cleared where the race sets up its cars
  (`DynamicsConductor__SetupGlobalStatusPre`), and a replay carries a mark for it.
- Applies to Spec II's added Beginner cups too, through event identity.

### 5.3 Penalties (M)

- **Contact.** Retail already has the whole mechanism: limits in the race row (seconds 0x88, wall 0x8A, car 0x8B), the timer
  (`AutomobileSetCrashPenalty`) and the message. Rally events on the disc already use 5 s, 8 and 20, the mod's own values.
- **Track limits.** Four wheels off, cutting across asphalt, and cones. Uses the triangle under each wheel and a map of legal
  road per course. Pit lanes are legal.
- **Cones** cost time once: the first time one is hit in a race. One that any car has knocked over lies where nobody put it, on the
  racing line for the rest of the race, and is free. GT4 keeps no note of that, so `gt4_rygar_object` does, asked where a car runs
  into one of the course's movable objects (`func_003E3C48`, `TestPylons`). A replay says which rule it was driven with: in one from
  before this, each hit costs what it did, or its cars would go elsewhere.
- **Four wheels out** is decision 50, and replaces 1.3.3's rule, which forgot everything whenever a wheel left the ground. The
  author's `WheelRule` and its tests are the reference.
- **Road maps**, in this order:
  1. The author's drawn limits, 27 layouts (`game/tracks/*.json`, `road`). Each names its collision mesh by a check value. All 27
     match the retail disc (measured), so they are used as they are.
  2. The author's automatic map (`generate-road-maps.py`), made from the disc at first use, for the other layouts it can judge.
  3. None: only wheels off the paved surface count, as in 1.3.3 on those courses.
  A map whose check value does not match the loaded mesh is not used, and the log says so.
- **The reason is new state.** Retail stores only the time left, so the cause is kept beside it, shown with the message, and
  worked out again in replays by the same rule.
- Player only. Not under B-Spec, on autopilot or after the finish. They do apply in qualifying, as in 1.3.3 (measured).
- Rally courses stay out, also in Arcade and the Event Synthesizer, as in 1.3.3.
- Option: length, 1 to 10 s in steps of 1, default 5.
- Risk: false positives. Every course needs a clean lap by the game's driver with no penalty.

### 5.4 Disqualification (M)

- Speed lost along the player's direction of travel over 6 game frames, 6 g or more, above 5 m/s. Jumps over 3 m in a frame
  are ignored. Not in qualifying, under B-Spec or on autopilot.
- Message for 3 s, player last, normal results. The impact and the limit are shown under the message.
- The player is put last in ComputeStandings, after GT4's own order.
- Measured from positions once a game frame, so it does not depend on the physics rate.
- Option: force, 4 to 12 g in steps of 0.5, default 6.

### 5.5 Qualifying (M)

- **Retail has half of it.** The championship loop already runs a qualifying session (command 20: `RaceFreePractice`, then the
  grid is reordered). Rygar Edition also handles command 20 in the single event loop.
- The single event's controller is allocated with 0x24100 bytes, the championship's with 0x24140. The larger size is needed
  to build a qualifying session in the same block.
- Best times are cleared before each session. Without a valid lap the player starts last. B-Spec skips it and starts last.
- The stopwatch selects qualifying by default. The wheel beside it starts the race immediately from last place.
  After a session only the race wheel remains. A new round, a new event and Retry offer both choices again.
- Extended Grid: rivals' times and the grid order for up to 64 cars, through `gt4_grid_slot`.

### 5.6 Starts (S standing, L rolling)

**Standing**: 4WD, FF, FR, MR, K-Car, Pickup and Sunday Cup, plus Four Cylinder with a Spec II image. Goes through the
start arbiter, on top of the existing `gt4_choose_start`.

**Rolling at 30 km/h**: Spider & Roadster, plus Super Wagon and Six Cylinder with a Spec II image. Two files; acceleration
together 25 m before the line; files merge after the start.

| | Six cars (1.3.3) | Bigger grids (proposed) |
|---|---|---|
| Front row | 120 m before the line | Same |
| Row gap | 16 m, 8 m stagger | Shrinks to a floor so that the last row stays on a usable stretch |
| Lanes | 2.25 m each side | Narrowed by the course's room, measured |

At 1.3.3's spacing 64 cars are 32 rows, about 500 m long, with the last row over 600 m before the line. Where even the
smallest spacing does not fit, the grid starts further back or the race stands, and the event page says so.

- **The two files are how every race rolls** (`TwoFilesFor`), whatever makes it roll: its course (more than half of GT4's have a
  rolling start, so four of the Clubman Cup's five races do), the cup, or the player's choice for every race. In every hall, Special
  Conditions too, in Arcade, the circuits' Family Cup, mod events and the Synthesizers' races, on dirt and snow as on tarmac. Not on
  the drag strips and Spec II's Valencia, which cannot roll. Licences and missions keep GT4's own.
- **The files follow the road.** The room beside the racing line is measured on the course's mesh, as the computer drivers' road is
  (`survey` in [rygar_start.c](../src/game/runtime/rygar_start.c)): both files move over where one side has none, draw in for a tight
  bend, and drive one behind the other where the road is too narrow for two. A barrier the mesh doesn't have is still learned by
  driving against it, on a straight. A replay says which way its files went; one from before the measuring plays by the old way.
- **Every car is put on the road.** GT4 looks for the road from 6 m above the racing line, whose height goes straight from one of its
  points to the next. Under the crest before Reverse Deep Forest's start the road is higher than that, so GT4 finds none and says
  height 0: cars 138 to 162 m before the line were put under the hill (its own six start further back). `gt4_road_above` in
  func_00363B10.cpp looks further up. Of the disc's other courses only Trial Mountain reversed has such a place, 2 km from its line.
  A replay from up to 0.11.5 starts as its race did (`GT4_ROLL_SURVEYED`).
- While anybody is in a file the cars take turns on one core, since a driver looks at the others; after that they run on several again.
- `test_start_e2e.py TestTwoFiles` checks the whole start in ten seconds, `TestEveryCourse` and `TestEveryCourseAsked` the run-up on
  every course, `TestOnAnyCore` that the race is the same however many cores drive it.
- Autumn Ring Mini reversed and Amalfi reversed keep the special grids of 1.3.3.
- **Not matched in retail yet**: the pace limiter (0x20DA78, 0x20DC18 in Spec II) and the lap release (0x208988). The port's
  own rolling start already does part of this (`gt4_roll_distance`, `func_00358608`, `func_00363B10`).

### 5.7 Used car dealer (L)

- All three lots in one list, each lot's cars, colours and prices exactly as GT4 or Z-tune made them.
- Filters, in two rows of three: country, maker, drivetrain, the least and the most price, and the order: price, power, year,
  both ways. A new choice that leaves no car for an older one takes that one's place.
- **The prices are typed** on GT4's own on-screen keyboard, which any page can open (`context.openOSKeyboard`). It is made for
  words: four characters a key, digits on the third page. `gt4_keyboard_numbers`
  ([number_keyboard.c](../src/game/runtime/number_keyboard.c)) gives it number keys and a line of help for the one time a page
  needs a number, and the port's `func_00250FC0` returns the pad's last buttons again, without which that keyboard never
  heard the pad.
- The cursor's arrow is on the paint of its car's card, in both columns. A car is there 0.3 s after its card has come in: GT4
  fades a car in over two seconds, which is made for a page with one.
- Marks: owned, sold out, best power-to-weight for the price. Pictures in the car's real colour.
- **Buy Used** on the event page opens it with only cars that may enter, and returns to the event page afterwards.
- Car pictures: by default (`rygar_dealer_cars = picture`, configurable in the launcher and in-game options) the cards of the dealer and the
  Auction show a picture of the car, so that both stay at 60 FPS on integrated GPUs. `real_car` draws the six cars live in 3D, with the
  focused one turning.
  - The pictures are photos of the game's own cars, 800x500, each in the paint on sale
    ([car_photos.h](../src/hal/rygar/car_photos.h)). The disc's own ones are 160x100, always in the catalogue's colour, and some 230 cars
    have only one of 56x30.
  - They come in one file, `car_photos.pak` beside the game, which the launcher downloads by itself while Rygar Edition is on
    (`Downloads.cs`; Z-tune, Rygar Edition, Car pictures stops or removes it, and `launcher_car_photos = false` in gt4.ini remembers that).
  - A car that isn't in it (a mod's, a paint of the player's own, or no file yet) is photographed by the game the first time a card shows
    it: its model is loaded, drawn once at 2560x1792 into a target nobody sees, on black and on white, and never again. Those go into the
    `car_photos` folder. The names have a hash of the model in them, so a mod's car never gets the disc's picture.
  - New ones: `tools/dev build`, `python3 tools/car_photos.py take build/car_photos` (every car that may be sold, in every paint: some 3600,
    half an hour with a GPU), look through them, `python3 tools/car_photos.py pack build/car_photos car_photos.pak`. Attach that to the release
    and put the release, its size and its SHA-256 in `Downloads.cs`: the launcher takes no other file. Pictures are not kept in Git.
- A purchase made for an event goes back to it, in the new car.
- Z-tune overlap: `used_cars`, `sales` and `owned_marks` keep working underneath. `quick_menu`'s lot entries open this dealer.
- Z-tune's Auction (`auction`, [AUCTION.md](AUCTION.md)): its list is drawn with the dealer's cards while the dealer is on. Only
  the list: what is for sale, the prices and the bidding stay Z-tune's, and so does the page where one bids.
- Z-tune's random lots (`random_lots`, 0.9.6): the page shows their cars, with the **RARE** and **TUNED** badges on the cards and
  in the line at the bottom. A tuned car's card shows its power and torque with the parts, the power as its Parts clipboard
  has it. A tuned car keeps its price and parts from the card to its own page and the garage.
- The event page's buttons (Garage from Z-tune, Buy Used from here) become one shared row that both register with.

### 5.8 Weather and night (XL)

**Kept from the mod**: season and licence odds, endurance fronts, the Christmas and July weeks, the Sunday Cup presets, and the
real-time 24-hour clock. Its planner (up to 24 rows a race, with something between them) made the weather up to version 4, and still
does for the replays of those.

**A sky without steps, a ground that fills** (weather version 5, [rygar_climate.h](../src/game/include/rygar_climate.h)). The mod's rows were
made for a PS2: one row a race in the first cups (so nothing ever changed there), the road from dry to soaked in 12 to 37 seconds, a shower's edge as sharp as
a kerb, and a place on the road either wet or dry to the tyres. There are no rows now:

- The sky is worked out for any millisecond of the race. A front builds its clouds, begins, swells and eases in gusts and lulls, and clears;
  a race has up to a handful, each with a beginning, an end and a strength of its own. The odds are the mod's. The clock runs in every race
  but Arcade's with a chosen hour.
- It falls everywhere alike, in broad bands, or in showers that drift over the course with the wind and have soft edges
  (`rygar_climate_shower`). How cold it is, which goes with the hour, says how much is snow: around 1 degree it is sleet.
- The ground is the lap in 256 stretches, taken on in steps of a quarter of a second (four seconds in endurance races, whose weather is five times
  as slow). Each has a film of water in millimetres, the film on the racing line, which the cars drive dry, the water in the
  hollows, which comes last and stays longest, and the snow on the road and beside it (the grass is white first). Water is on its way
  to what so much rain keeps there: a drizzle never floods a road, however long it lasts; a cloudburst does in minutes.
- A place's own film, puddle and white come from its stretch and from the ground's unevenness (`rygar_climate_spot`). The tyres
  and the picture work out the same numbers, one in C, the other in the shader (`Spot`): **change both**.
- Where along the lap a place is, and how far from the racing line, comes from the course's corners
  ([ground_map.h](../src/hal/rygar/ground_map.h)): GT4's own racing line laid along them.

| Steady rain, 15 minutes of it | Film | Road under puddles | Grip, of a dry road's |
|---|---|---|---|
| Drizzle (0.08) | 0.2 mm | 1 % | 0.94 |
| Light (0.17) | 0.5 mm | 2 % | 0.80 |
| Rain (0.30) | 0.8 mm | 6 % | 0.66 |
| Heavy (0.55) | 1.5 mm | 22 % | 0.61 |
| Storm (0.95) | 2.4 mm | 56 % | 0.54 |

Snow makes a road white in one minute (heavy) to seven (light). A race's whole ground costs 5 to 45 ms, a few microseconds a step.

**The road under a wheel.** GT4 has a wet road and snow of its own (Tsukuba Wet, the snow courses): each is a surface, with its tyre
curves, its noise and its spray, and the AI knows them. So a wet or white place on the road *is* that surface for the wheel that
stands on it ([func_00369888](../src/game/override/race/unit_00364818/func_00369888.cpp), `rygar_weather_surface`): asphalt becomes the
wet asphalt, kerbs and paint the wet ones, all of them snow under a cover. Grass and gravel stay what they are. The course's tyre
noises for them are loaded with the race ([func_00360348](../src/game/override/race/unit_0034E9A0/func_00360348.cpp)).

**Grip.** Since weather version 5 it goes from the dry road's to the wet one's with the film, on to a cloudburst's, and to the snow's with the white
(`rygar_climate_hold`). GT4 has no tyre curves between a dry road and a wet one, so the wheel has the nearer one's, with the factor that makes this
tyre's grip what it should be: nothing jumps where the one takes over from the other. A puddle takes up to 13 % more from a fast tyre.
Below is what a full film, a cloudburst and snow come to, and all there was before: a factor on top of that surface's own curves, applied in [func_003535B0](../src/game/override/race/unit_0034E9A0/func_003535B0.cpp), right after the tyre curve
(`func_00351850`). Retail already scales wheel values at this place for its handicap.

| Surface | Factor (R and S: how much rain and snow falls, 0 to 1) |
|---|---|
| Wet | 1.10 - 0.18 R: a damp road is better than Tsukuba Wet, a cloudburst worse |
| Snow | 0.74 - 0.10 S |
| Ice | 0.50 (since version 5 snow gets as slippery as 0.66 little by little, from -1 to -6 degrees) |

It counts from the start. Braking takes about 1.6 times as long as on a dry road in rain, 1.8 times in a storm, twice on snow.
(1.3.3's own formulas lose up to 28 % on the *dry* road's curves over minutes; a replay from before keeps them: `way` in the plan.)

**Roofs.** Nothing falls in a tunnel, and its road stays dry. When a race with weather loads, [roofs.h](../src/hal/rygar/roofs.h) makes a map
of the course from above out of the course as GT4 draws it (its models, placed as its draw programs place them): for each metre,
how high the topmost thing over it is. Things no more than two metres wide, such as banners and cables, keep no rain off. Where a
roof ends and the ground under it does too there is a wall (also where the ceiling reaches a few metres past the ground's end:
`TestTunnelBesideAWall`): nothing is blown in through it, and the strip along it, where a vault is too low to be a roof, is dry as well
(`TestVault`). A roof counts for the ground from two metres over it, for what is in the air right up to the ceiling (`TestLowCeiling`). One map serves
everything: each drop and flake asks it for its own place, leaning with the wind at the mouth of a tunnel; so do the ground's
wetness and whiteness, the surface under the wheels, and the sound at the camera. It takes 50 to 120 ms, 360 on the Nurburgring, once as the race loads.

**Drawing** is new, for the port's renderer:

1. **Labels.** The renderer cannot tell road, scenery, car, sky, effects and HUD apart: a primitive has only GS registers, and
   the lighting pass guesses where the world ends by counting (`PlanSsLight`). Game code around the course, car and sky
   drawing must mark its draws. `GsBatch` already sends a marker along the same path. What shines of itself is drawn after the
   pass, behind the mark: the lamps' flares, and the exhausts' flames (Z-tune's and GT4's), which `func_00452AC8` hands to
   `gt4_rygar_scene_later` and which light what is behind their car, not through it.
2. **Environment state** per frame: time, sun and moon, sky colours, fog, rain, snow, wetness, lamps.
3. **Relighting.** Course light is baked into vertex colours, so a time of day is a tint by label, plus the sky.
4. **Passes** in the place the screen-space lighting uses ([sslight.h](../src/host/sslight.h)), which has depth, camera and sun per
   view: wet road and reflections, headlight beams, fog. Precipitation follows, before the HUD.
5. **Headlights** are spotlights tested against depth, in place of the PS2 light textures and triangle clipping. Automatic
   at dusk and in heavy weather.
6. **Trackside lights.** The author's 8,318 lights over 70 layouts (up to 452 on one), lit from 18:30 to 06:00: position, colour,
   strength, reach, direction and cone. A course that places its floodlights by a template (Beginner Course) has them at each place
   ([rygar_data.py](../tools/rygar_data.py), `standing`); every lamp is within 2 m of something the course draws. They are read from the mod's data into the scene's light list. The nearest are lit per
   pixel, sorted into screen tiles, and how many depends on weather quality. One layout, `tt_valencia`, is not on the retail disc.
7. **Lamp posts.** The author's catalogue of 11 kinds (`game/lamps.json`) says where on the disc each model is, so it is cut from the
   player's own courses. No layout has any placed yet; the format is supported so that they can be added as data.

**One picture, one light.** With the frame rate uncapped the game's thread can be dozens of pictures ahead of the renderer, a
frame can end in the middle of a picture, or hold two, and GT4 takes turns with two Z buffers. A picture drawn with anything
but its own data is a flash of daylight, or is lit through the wrong depths. So:

- A picture's camera, its depth mapping (from the projection, exact) and its lamps are kept under its number until it is drawn.
- The renderer finds the target and the Z buffer between that picture's own marks (`PlanEnvWorlds`), not from the whole frame.
- A picture that has begun when a frame ends goes to the next frame whole (`TakeBegun` in [gs.cpp](../src/hal/gs.cpp)).
- What is sky and what is scenery behind the course (the mountains) is told by the depth GT4 marks it with (race
  `func_00342470`). GT4 draws that mark in whatever colour the last picture's HUD ended with; it has its own now, as with the
  time gap's last one, faded to nothing, the mountains were sky for a step (`TestTimeGap`).
- What is road is told once the course is drawn and before a cone or a car stands on it (mark 4, `envlight::DrawGround`), and only
  where nothing has come before it since. The drawn road lies some centimetres off the collision mesh, more seen from afar, so a
  car's lowest part cannot be told from it by its height: a replay's long lens made bumpers and wheels wet road that mirrored the
  sky, as if the car were see-through (`TestCarOnTheWetRoad`). What the road mirrors under a car is the car's floor (`ThroughCar`).
- The log says when a picture misses its light, and `get_race_state` counts them (`weather.unlit`): it must stay 0. To look at every
  picture shown, run with `GT4_REPLAY=1` and press F9: the last 4096 are written, small, as `seq_*.png`.

**What stands before the sky.** A sky of ours can only take the place of GT4's where nothing is drawn over it, and the depths do not
tell: GT4 draws leaves, wires and whole rows of far trees over the sky without a depth, or half through. So:

- The picture is copied when it is sky alone (mark 5, `gt4_rygar_scene_sky`, before the course is drawn; `KeepSky`). What differs from
  that copy is scenery, and how much of a pixel it covers follows from by how much. Its own colour is lit, the rest is our sky
  (`EnvPS`, `TestFarTrees`).
- The hills of Mid-Field are painted in the photograph of its sky, and nothing marks them. What is low there and far darker than the
  sky above it is taken for hills (`Hills`, `TestPaintedHills`).
- A lamp beside the track shines only when something is drawn where it hangs: GT4 leaves masts out by distance and by the part of the
  course the car is on, and their lamps floated in the dark. `HeldPS` looks for that once a picture, into one pixel per lamp. A lamp
  that is a shape of the course's own, which most are, is there when GT4 has drawn that shape (`gt4_rygar_env_drawn`): also one that is a flat
  picture without a depth.
- The author's list of lights leaves out the two-headed street lamps beside Tsukuba's back straight and at the old Fuji: they are in
  [street_lamps.h](../src/hal/rygar/street_lamps.h), at the masts of the courses' own models (`TestStreetLamps`).
- That list lights the road; it does not say where a lamp is. It has one light for a whole rig, or one in front of it, on its arms or
  on a mast's loudspeakers. So [lamp_heads.h](../src/hal/rygar/lamp_heads.h) finds the lamps in the drawn course when it is loaded:
  by the check value of the picture a lamp is painted with, and where on that picture it is. Each lamp belongs to the nearest light. The road is lit
  as before, and the glow is at every lamp, seen from the side it faces. From 120, 180 or 260 m on (by the weather's quality) a rig is one glow
  again. A light with only other lights' lamps around it does not glow (Kashiwa's loudspeakers, `TestLoudspeakersAreDark`); one with no
  lamp we know of near it (tunnels, city streets) glows where it is, as it did. The lamps of a tunnel that the list leaves out (both of Grand Valley's, Trial Mountain's) get a weak light
  each, `TunnelLight`: 8, 16 or 32 of them at a time, beside the listed ones. A part of the picture has room for 159 lights
  (`TestLampsOfATower`).
- The glass of each lamp shines too, as on the courses that GT4 has painted for the night (Special Stage Route 5): white in its middle, its
  light's colour towards its edge. `lamp_heads.h` says where on a lamp's picture the glass is, and gives it as pieces of the course's
  own triangles; they are drawn over the finished night (`GlassPS`), hidden by what stands before them
  (`TestGlassOfTheLamps`). Suzuka's loudspeakers, which the author's list has lights on, are dark.

**Lamps with a body** (`lamps_3d`, "3D track lamps", its own switch; [lamp_models.h](../src/hal/rygar/lamp_models.h)). Suzuka's and Capri's
street lamps are flat pictures on the disc, and Autumn Ring's floodlights are painted on a board. While the switch is on they are models: tubes, caps
and glasses laid out on the very picture they replace, in that picture's colours and the light GT4 has given it, by day
as well, with weather or without. Nothing on the disc changes, and nothing of the disc's is shipped: when a race loads, the course's table of shapes
is told to use ours ([lamp_models.cpp](../src/hal/rygar/lamp_models.cpp)), and gets its own back when the switch is off (`TestLampsWithABody`,
`TestFlatLamps`). The packets lie in the code region, where GT4 never puts any (`DmacHostBlock`). The floodlights of the other
courses are models on the disc already; the picture at Grand Valley that looks like a lamp is the arm of a sign.

**Whose lamps shine.** A car's lamps are in the picture when GT4 draws the car (`RacePS2Base::isRenderCar`: the cameras of the
menus around a race show none), or when the camera rides in it. The replay's cameras look at cars from far away through lenses up
to 17 times as long as the race's views: how far a car seems, not how far it is, decides how finely its lamps are drawn, and
its two headlights stay two for as long as they are a pixel apart.

What is lit on the car itself is GT4's own picture of a lit lamp, which the night used to darken with the rest of the body. GT4 draws a car's
lamps one way when they are out and another when they are lit: what only the second has is what shines ([car_lamps.h](../src/hal/rygar/car_lamps.h);
798 of the 807 cars have such headlights, 800 such tail lamps, the others have none on the disc). Those shapes are marked while GT4 draws them
(marks 7 and 8) and drawn once more on the finished night (`LampsAgain` in [gs.cpp](../src/hal/gs.cpp), `TestLampsOfACar`).

A cockpit's instruments are lit with them (`LitDials` in [dash.inl](../src/host/renderer/dash.inl)): their ink and needles are drawn once more on
the finished night too, in the colour the car's lighting has (`dial_light`, [COCKPIT.md](COCKPIT.md)), while the lamps are on.

**The sun goes round** ([sun.h](../src/hal/rygar/sun.h)). GT4 has painted each course for one place of its sun. The day's way across the
sky is turned so that it goes through that very place in the afternoon: at that hour the picture is GT4's own. Since weather version 4,
twilight lasts a realistic ~115 minutes and golden-hour warmth peaks right at sunrise (06:10) and sunset (18:20), while the moon rises,
sets and brightens by its phase (dark at new moon, opposition surge at full). Its disc, its rays
(scene flag 0x400) and the cars' shadows go with it (`gt4_rygar_env_sun`, `rygar_weather_sun_at`, `TestSunByDay`, `TestNoSunAtNight`,
`TestNoSunBehindClouds`). A test of the rays needs a race that runs: stepped, they blink.

**The sun is one thing in the world, and what is before it hides all of it** ([sunlight.h](../src/hal/rygar/sunlight.h)): the disc, the rays, the
light, the shadows, and what a car gets of them. GT4 has several suns: one painted on the road, one in each car's light, a disc that is drawn before
the scenery and rays that look for it some pictures late.

- *Hills painted on the sky.* Mid-Field's and some others' are part of the sky's picture, without a depth, and a low sun shone in front of them. How
  high they stand is read from the sky's pictures all round (`casters::HillsOf`, half a degree each); the sun goes down behind them with its disc,
  its rays, its light and its shadows (`OverHills`, `gt4_rygar_env_sunlight`, `TestTheSunIsBehindTheHills`). A sky whose hills are painted into an
  opaque picture of it can't be told from one with clouds: none are known there.
- *Mountains beyond the course* (the scene's far set, slot 0x58) throw shadows too: El Capitan's valley has none of the morning's sun
  (`TestTheMountainsKeepTheSunAway`).
- *The rays* go by a few rays from the camera through what stands there (`SunBlocks`, `gt4_rygar_env_sunseen`), besides GT4's own test, which comes
  late: behind a crest or a house they are gone at once. Leaves are left to GT4's.
- *A car's shadow* was as strong as the shade that GT4 has painted on the road below it (a byte in the collision mesh), for a sun that never
  moves: at Seattle at noon it was in the shade in the sun, and the other way round. Now five rays from the car to the sun say it
  (`gt4_rygar_env_car_sun`, `TestACarIsInTheSunItself`). *Its light* is the full one, as the picture's shadows are laid on it as on the road
  (func_0038EFF8): both together made a car in the shade a fifth as bright, and the road half.

**Shadows** ([casters.h](../src/hal/rygar/casters.h), [castshadow.cpp](../src/host/castshadow.cpp)). GT4's shadows are flat dark shapes painted
on the road and the walls, and stay there at noon and at night.

- The painted ones are taken away while there is weather (their corners get the colour of a clear road in the course's file as it lies
  in memory) and put back when there is none (`gt4_rygar_course_paint`). A skid mark is drawn like a shadow: a shadow is what
  has something between itself and GT4's own sun. Some (New York's, El Capitan's) are black pictures drawn with bright corners: the picture
  itself is looked at, and how much of what it covers is in that shade. Those of some bridges (Autumn Ring's) are no shapes but the road's own colours: from
  their hard edge on, the dark part of the road gets the brightness of the road beside it.
- Real ones are drawn from what stands on the course, leaves and fences with the holes of their pictures (whose mipmaps keep their
  alpha-test coverage across cascades so foliage and catch fences do not disappear from afar), into three maps shifted ahead of the
  camera along its view direction, and one of 4.4 km for what lies past them; a map is made anew only when the camera or the sun has moved far enough, and at low sun its vertical
  extent fits the course's height span rather than wasting resolution on empty sky. Another map looks straight down: how much sky a
  place sees (under a bridge it is darker, but not by night, when the sky has no light to keep off) and whether a bridge is between a mast's lamp and the road.
- *A tunnel is no bridge.* GT4 has painted its tunnels dark, with their lamps' light on road and walls, and darkens a car in there: nothing comes on
  top of that. Under a bridge it is the sun's shadow. What tells them apart is how much of the sky is seen from below, worked out once a course by 48
  rays from each place under a roof (`OpenUnder`, `RoofMap::open`): tunnels .00 to .03, bridges and viaducts .04 to .5, and a tunnel's mouth goes
  from the one to the other (`TestATunnelIsAsPainted`). The map from above, blurred over 13 m, took the ground beside a tunnel for open sky, and half
  of its light was gone.
- *A tunnel at night* is as by day: GT4 has painted what its lamps light, and the night's dark is not for that (`TestTunnelsAtNight`; the lamps went
  dark with the rest). That is so only near its lamps (`LitUnder`, `RoofMap::lit`: whole up to 16 m from one, none from 28 m): Trial Mountain's leaves keep the sky
  out as well and have none (`TestTheWoodsAtNight`), and what is painted bright and grey by a mouth is daylight. The beams of cars find a road there
  that is as light as the one outside, not the near black it is painted with.
- Sampling uses a center-inclusive blocker search (so thin poles, gantry beams and branches cannot fall into a blind spot), a bounded
  normal offset with analytical receiver-plane depth slope, and world-consistent penumbra scaling so shadows do not retract or appear
  only when the car enters the near cascades (`TestSunriseShadowsKeepTheirShape`).
- They get weaker from 0.7 of clouds (of 2) on and are gone from 1.1 (`rygar_weather_sun`): by how much of the sky is covered. A single
  cloud that goes before the sun takes them away as well, with the sun's light, disc, rays and the car's shadow, and gives them back when it
  has gone by ([clouds.h](../src/hal/rygar/clouds.h): the sky shader's own clouds, worked out where the sun is; `gt4_rygar_env_sunlight`,
  `TestACloudBeforeTheSun`). Change its numbers in both places.
- They are as dark and as blue as the painted ones were. Among high houses the eye gets used to it, as GT4 has painted it (`shut`):
  by how much of the 48 m around lies in the shade (`ShadePS`). All the shadows in the picture go by it, so it is kept from picture to picture
  and changes with the metres the camera goes (a tenth of the way in a hundred): worked out afresh for every picture, it made all the shadows
  flicker at each crossing of New York (`TestShadowsKeepTheirLight`). At GT4's own hour the 32 asphalt courses are as bright as GT4 has them (`TestShadowsOfTheSun`).
- GT4's shine on a dry road towards its sun (`RacePS2Base::render_reflection`) has holes where the painted shadows are. Ours is laid in its
  place: a glow about the sun's bearing, exp(-(angle / 42 degrees)²), as strong as the course's number says (`Shine`).
- Nothing of the light on the road may end at a distance from the camera or a height in the picture: the end goes along with the car and looks
  like a shadow that is taken away ahead of it. The shine ended just below the horizon, and the map from above at 60 m, now at 180
  (`TestTheRoadAheadKeepsItsLight`, `TestTheShadeAheadKeepsItsLight`: a place on the road is as bright from afar as from near).

**A car's beams** light the road well for some 70 m and reach 130 (`kBeam`, `kBeamReach` in [envlight.cpp](../src/host/envlight.cpp)); the
lamps themselves look no brighter for it (`BEAM` in the shader), and what it falls on eases off below white, on snow too. Dirt on the glass
takes light away: the car's own dirt as GT4 counts it (`gt4_rygar_weather_dirt`, 0 washed to .8; rain, snow, gravel and grass bring it, GT
Auto's car wash takes it off) is all of the light when clean and 30 % from .6 on (`ThroughDirt` in
[head_lamps.h](../src/hal/rygar/head_lamps.h), `TestBeams`, `TestOwnDirt`). Each car goes by its own, opponents too; Arcade's cars are
always clean, for GT4 lets them get no dirt.

**The cars in that light** are as round as their meshes know them to be. The light works on the finished picture, whose depths know a car's flat
triangles alone: in the beams of the car behind each was lit by itself, bright patches with straight edges and a row of dashes where the light
ends. The cars' solid shapes are therefore drawn once more just before it, with the directions in the corners of their meshes, into a picture
that the lamps' and the moon's light read (`DrawCarNormals` in [car_normals.inl](../src/host/renderer/car_normals.inl), `Round` in
the shader; `TestACarIsRoundInABeam`). Only while lamps burn or it is night, and to 150 m, further through a long lens. The course has no such
directions and stays as it was, and so do our own meshes and the cockpit.

**The night** is as dark as GT4's own night courses, so that what lights it are lamps. A beam is a narrow core and a weak wide light, less
with the distance: a pool on the road, on the walls and on the cars (`Beam`, `TestSeattleAtNight`). Clouds are heaps with
frayed edges, lit from where the sun is (`Clouds`). Three races in ten have none, but while it rains or snows and before it does
(`rygar_weather_clear`, since weather version 3; the odds of rain, snow and fog are the same), and neither has Arcade's Clear.

**A night course by day.** Route 5, George V and Hong Kong are painted as nights: a quarter of the light, in the colours of their corners,
with the lamps' pools in it. A light laid over the finished picture can't undo that: it was a grey veil, with every lamp on. So the course
itself changes with the hour ([day_paint.h](../src/hal/rygar/day_paint.h), `gt4_rygar_course_day`), in 64 steps from its night to its day,
and is GT4's own to the byte by night and without the weather (`TestNightCourseByDay`, `TestNightInParisByDay`, `NightByDay` in the unit tests):
- Its corners get an even light, `kLight`. The sun's shadows and the shade below things come from the picture's own light as everywhere.
- Pictures that are a night themselves (Route 5's houses, the far shores; `kHouses`, by their check) get other palettes: concrete, and dark glass
  for a lit window. Lit shop windows in the middle of an ordinary picture stay (Hong Kong, Paris).
- Glows go out: the ones that are part of the course (`kGlows`), the stars of Route 5's street lamps (the file's billboards, `BLBd`), and GT4's
  flares (`gt4_rygar_lamp_shines`), these on every course. They come on one after the other around sunset (`rygar_weather_street_lamps`).
- A tunnel keeps its lamps (`Tunnels`: from 6 m behind its mouth to 24 m, where it is as dark as it gets).
- Only the cars are lit by GT4's night still: the picture's light makes up for it, and leaves them the colour of their paint (`dayPaint` in
  `envlight_hlsl.h`). The sky is blue (`TestDayOverANightCourse`).

**Each lamp's glow is its own.** GT4 tests whether a lamp can be seen with a patch that is read back some pictures late, when the lamps may
have other numbers. Through a replay's long lens the headlights of a car hidden by the one before it took that one's light, and shone
through it. Each patch has its lamp's number in its colour now ([lamp_key.c](../src/game/runtime/lamp_key.c), `TestGlowBehindACar`).

**Triple screens.** A side screen's projection is turned (`src/hal/triple.h`): it looks another way than the camera. `gt4_rygar_env_begin`
takes the way it looks from the projection's w and turns the world, the cars and the depths into it (`TestTripleScreen`).

**What it costs.** The lamps' light and the mist change little from one pixel to the next, so `AirPS` works them out for one pixel
in four, and `EnvPS` takes them from the ones around it that show the same surface. At high quality only the wet road's mirror uses it.

A shader pays for the lamps' code in every pixel, used or not. So `EnvMostPS` (at night `EnvDarkPS`, without the sun's shadows) draws the pixels
for which that quarter does and marks them in a stencil, and `EnvPS` draws the few that are left. `GT4_ENV_WHOLE=1` has it draw all of them: the
picture is the same. With no lamp and no mist neither the quarter nor the second pass is there. The compiled
shaders are kept in the renderer's shader cache ([shader_cache.h](../src/host/shader_cache.h)): from the second start on the light is ready in
0.4 s, not 3.7. Seattle, 6 cars, scale 4, Radeon RX 7900 XT, the
whole GPU's time a picture, 0.10.1 and now: noon 2.64 and 2.02 ms, night 2.21 and 2.28, a storm at night 3.69 and 3.77.

Where nothing falls and nothing lies on the ground (`Dry` in [envlight.cpp](../src/host/envlight.cpp)) the same shaders are used compiled with `DRY`,
which has no rain, snow or wet road in it: the picture is the same (`TestDryShaders`; the sixth number in `GT4_ENV_LIVE`'s file, 1, or `GT4_ENV_NO_DRY=1` has the
whole ones draw it). FXC works out both sides of a `?:`, so what is dear stands in an `if` with `[branch]`. Neighbouring barriers go in one call. Special
Stage Route 5 at night, 6 cars, 1920 x 1080, the same card, the light's own passes: 0.249 ms a picture before, 0.10 now. At high quality every pixel has its own lamps: `EnvPS` with `DRY`, by night
`EnvNightPS`, and no quarter, which only a wet road reads (`TestDryShadersHigh`). `GT4_PROF=1`
with `GT4_GPU_SECTIONS=1` counts each of them as `line 90NN` (`Mark`).

What is only looked at takes its random numbers from a small texture (`Soft`); where the road is wet or
white keeps `Noise`, which must be the numbers of the grip. A storm at night with 16 cars (Tsukuba, 1720 x 1440, scale 4, a Radeon RX
7900): 190 pictures a second before, 264 now.

**What the tyres throw up** is GT4's own (`RaceSmoke`), by a table in each course's scene. A course GT4 has neither rain nor snow on
has blank rows there: its spray was opaque black, blots on the cars, and its snow a rally's brown dust. A race that can have either
gets a copy of the table with rows of ours, drawn behind the cars as on Tsukuba Wet, and no brighter than the hour and the clouds
(`gt4_rygar_weather_smoke`, `TestSpray`).

Known traps: GT4 draws the ground without writing depth (the lighting pass redraws it into a copy); triple screen and VR
have one camera per view; the lighting pass and frame interpolation turn the fast model path off.

**Rain and snow fall in the world.** Each drop has its place in one of five boxes around the camera (8 to 384 m) that repeat
endlessly, so the camera moves among the drops and none moves with it. A streak lies along the drop's own fall, gravity and wind, however fast
the camera goes (`TestRainInTheWorld`). They are drawn as quads into a picture of their own, against
the course's depth, and that is laid over the scene (`DropVS`, `DropPS` in [envlight_hlsl.h](../src/host/envlight_hlsl.h)).

**A shower is seen from outside it.** The renderer has a map of how hard it rains or snows over the whole course, 64 or 128 cells square, made from
the lap's plan whenever that changes (`MakeField`, `FieldAt`; since version 5 from the drifting showers themselves, `Showers`). A drop or flake is drawn when it falls where the particle is, not where the
camera is, and the precipitation between the camera and what it looks at greys the view with the distance (`Veil`, `TestShowerFromAfar`),
in sheets that stand in the world and drift with the wind. Under a roof there is neither rain nor mist in the way (`TestTunnel`).
Since weather version 4, new puddles and snow cover form only where rain or snow actually falls (`TestNoPuddlesWithoutRain`,
`TestLocalizedSnow`, both with version 4's weather, as an old replay has it); pre-existing puddles or snow from the start of a race remain and gradually dry outside any shower. Snowflakes flutter
gently as they fall.

**Drops and flakes at once.** In sleet each of them is one or the other, by its own number against the share of snow: there is one set, not two.
Only as many are drawn as the hardest rain near the camera asks for, and none where it does not fall. A thin film darkens the road before
it shines, and its mirror is dull; where white and water meet there is slush.

**What the wet road mirrors** it mirrors along its own slope: the collision mesh's normals, smooth over the triangles that meet, are drawn
beside the mask's depths (`Slopes`, `SlopeIn`). Taken as level, High Speed Ring's banking had a dark wedge across it
(`TestBankedMirror`). No puddles stand on a slope. Puddle shapes use domain-warped rotated noise (no axis-aligned grid blotches),
active rainfall draws procedural expanding concentric ripples on open road, and screen-space reflections use per-pixel jitter plus
binary refinement to eliminate horizontal stepping bands. The ripples fade where a pixel is larger than they are, and the mirror dulls there.
Beside the picture, the scenery is taken to go on as at its edge.

**The hands feel the road.** How loose it is under the wheels (`gt4_rygar_weather_loose`: 0 dry, 1 ice) goes to the controller with
the car's speed, ABS and slip (`gt4_pad_feel`). A DualSense's brake is softer and firm later, its ABS begins sooner and throbs slower
on snow; the throttle buzzes sooner but lighter than on a dry road (a strong buzz in the middle of its travel pushed the finger off
it), and before that it flutters on standing water and crunches on snow. With GT4's
Vibration on, every pad has a faint hum on water and a roll on snow. A wheel's steering force is up to 35 % lighter. On a dry road
all of it is as without the mod (`TestDryHands`, `TestWetHands`, `TestSnowyHands`).

**Look and quality are separate settings.** The graphics preset picks the style (PS2-like or modern). Weather quality (Low,
Medium, High) sets how much is drawn: beam detail, reflection resolution, particle count. Neither changes grip, rain
intensity or how far one can see. Night brightness is a third setting and changes only the picture.

**Up to 64 cars at night**: every car's lamps glow. Full beams go to the nearest cars, simpler ones to the rest, by quality.

**Where it is unavailable**: the old renderer and the 32-bit build. The whole feature is off there, because a slippery road
with no visible rain would be unfair. Courses without a profile (dirt and snow) are greyed out in Arcade, with the reason.

**Sound**: rain on the car, wind and thunder are synthesised and follow the weather. Rain is muffled under cover. The wet-tyre
noise is the disc's own (`func_00360348` chooses the voices).

**Menu backdrops**: the pre-race menu shows the start conditions, the post-race menus the conditions at the finish.

### 5.9 Circuit Experience (XL)

- 49 circuits, 166 sectors and 49 full laps, a provided car for each, driving aids off.
- 25 circuits open, 24 locked "in calibration". All 49 courses are on the retail disc (measured).
- Bronze, silver and gold; hidden platinum on full laps. Limits: platinum +0.5%, gold +1.5%, silver +4.5%, bronze +10.5% of
  the reference time.
- Bronze in every sector opens the full lap. Licences None, B, A, IB, IA open the groups.
- Credits once per medal level; a prize car for a circuit's first platinum, dealt by the prize randomizer if it is on.
- Conditions are fixed: dry, day, no wear, none of the four sliders, whatever else is set.
- **Built on GT4's licence flow**, as in 1.3.3: a sector is run as a B licence test with its own start and finish, a full lap as an
  S licence test. The countdown, timing, ghost, medals and result screen are then GT4's own.
- Records go in module storage. Looking up a race's record already has a hook for this
  ([func_00430D20](../src/game/override/race/unit_004271E8/func_00430D20.cpp), used by mod events).
- **Medal times are provisional** until checked: they were driven on Spec II's physics. Physics other than 360 Hz need a check too.

Replacement cars, approved by the author:

| Circuit | 1.3.3 | Here | State |
|---|---|---|---|
| Seoul | `tascani_ccs_03` | `tiburon_gt_v6_01` (Hyundai Tiburon GT V6) | Timed: needs a new reference lap |
| Le Mans | `gt_one_race_99` | `gt_one_race_exxon_99` | Locked |
| Le Mans, old | `_905b_evo1_92` | `_905b_evo1_exxon_92` | Locked |

With a Spec II image Z-tune may add the original cars. The provided car stays the same for everybody, so times compare.

### 5.10 Not carried over

| Part of 1.3.3 | Why |
|---|---|
| Spec II base, own save id | The base is the player's retail disc |
| Event garage filter | Z-tune has it (`event_garage`). Without Z-tune: proposed to move it to a shared feature |
| Module loader, decompressor, split memory region | PS2 memory limits |
| Framebuffer padding | A PS2 display fault |
| GS and VU drawing code | Replaced by the scene interface |

### 5.11 Snow tyres (M)

`snow_tyres`, on with the edition. GT4 sells snow tyres for its rally cars only and lets nobody change to them in a race. Here every
car can have them, in every race on tarmac, and they are worth it only on snow. The rules are in
[rygar_tyres.h](../src/game/include/rygar_tyres.h), what a race does with them in [rygar_tyres.c](../src/game/runtime/rygar_tyres.c).

**Bought and fitted.** The Tune Shop's list of a car's parts is made in [func_00449E10](../src/game/override/race/unit_004271E8/func_00449E10.cpp),
which adds a row of the disc's own snow tyre (`ft_nsx_01_m`, `rt_nsx_01_m`) for a car that has none. The part in the garage is therefore
GT4's, and a card with it loads in a game without the feature. Three things in the scripts are changed as they load
([snow_tyres.cpp](../src/hal/rygar/snow_tyres.cpp)): the race page no longer swaps them for sports tyres, the car's settings let them be
chosen, and Arcade has them after the last tyre of the car's group. The dirt tyre stays GT4's.

**What they hold**, on top of the surface's own curves, of the weather and of GT4's grip of the tyre:

| Road | Factor |
|---|---|
| Snow | 1.5: from 0.62 to 0.92 of a wheel's load, a stop from 40 m/s in 225 frames where sports tyres need 295 |
| Wet | 0.80 |
| Dry | 0.88: the same stop in 230 frames where sports tyres need 165 |

The snow and dirt courses are left alone: GT4's tyres and grip.

**In the pits.** GT4 lets a car change within the group it started on (normal and sports, or racing) and keeps those parts from the start
on. Snow tyres are now one more choice at the end of both lists, if the car owns them; a car that starts on them gets back to any
tyre it owns, up to the best the event allows. In Arcade it has them all, as there it has all of its group.

**The computer's drivers** (the modern ones) decide by what their own wheels have run on. On the grid they take snow tyres if the road there
is white and that pays over the race. After that, at about two thirds of each lap from the second on, each works out what the other
tyres would win over the laps left, from how much of the lap was white and whether that is growing, and comes in if it is more than a
stop costs (32 s, for each driver a little more or less, so that they don't all come in together). A stop for fuel or worn tyres uses
the same sum. With few laps left they stay out. They go back to the tyres they came with when the road is clear.

**Replays** carry a mark for it. The player's changes are in the replay as they always were; the computer's drivers think again, from the
race alone, and so stop in the same laps. A replay from before has no mark and is driven as it was.

## 6. Screens

### 6.1 Launcher

The Mods tab gets a "Built in" card above the installed mods:

```
MODS
+----------------------------------------------------------+
| Rygar Edition 1.3.3                 built in       [OFF] |
| Time and weather, qualifying, used car dealer, circuits  |
| by Rygar Nelson                              [ Options ] |
+----------------------------------------------------------+
Installed mods
  Loud Jukebox   1.2                                 [ON ]
```

Options opens the page. A data mod with switches opens the same page with its own contents.

```
RYGAR EDITION                                       [ON ]
Preset  [ Full edition v ]        Full / Rules only / Custom

TIME AND WEATHER                           restart needed
  Dynamic time and weather                           [x]
     How often         -----o----   normal
     Quality           [ Medium v ]
     Night brightness  -----o----   realistic

RACE WEEKEND
  Qualifying                                         [x]
  Start types                                        [x]
     Overridden: Start type is set to Standing
     Super Wagon and Six Cylinder need a Spec II image

RULES
  Penalties                                          [x]
     Length            ----o-----   5 s
  Disqualification                                   [x]
     Impact            ---o------   6 g

ECONOMY
  Higher payouts                                     [x]
     Multiplier        --o-------   x1.5
  No wear in Beginner events                         [x]

GT MODE
  Unified used car dealer                            [x]
  Circuit Experience                                 [x]

[ Reset tips ]   [ Restore defaults ]
```

- Turning any switch or slider off its default sets the preset to Custom.
- A feature whose need is off is greyed out, with the reason in one line.
- After a session, "Not applied" replaces the switch's line where a patch failed, with the reason and the other mod's name
  if there is one. The game writes this status when it exits or loads the menus, so it is never earlier than that.

### 6.2 In-game settings

A "Rygar Edition" page under Options > ReGPU, from the same schema. Rows that need a restart say so. During a championship,
race rules carry the line "Applies from your next championship". Menus and drawing settings are never held back.

### 6.3 Event page

```
SPIDER & ROADSTER                    Race 1 of 3
...                                       2 laps
Prizes   (after the multiplier)

[Q] [ROLLING] [5s] [6g] [RAIN]
 Qualifying session before the race

[Cancel] [Garage] [Buy Used] [OK]
```

- Icons, in fixed order: qualifying, start, penalties, disqualification, weather. A rule that is off, or not for this hall (4.5), has
  no icon. The start is on every event's page.
- The start is the one the race will have (`gt4_rygar_start_of`, the same answer as `gt4_choose_start`): the player's choice, else the
  cup's, else the course's. One page stands for all of an event's races, so it says Rolling, Standing, or Mixed with how many roll.
- The icons can be focused; the focused one's text is the native tooltip.
- Widescreen and 4:3 are both checked, with four buttons in the row.

### 6.4 Pre-race menu

```
First visit              After qualifying
> Qualifying             > Race   P2, 1:32.418
  Race (start last)
  B-Spec                   B-Spec
  Settings                 Settings
  Exit                     Exit

```

```
Beginner Course                19:00 [moon] [dry road] >> [rain ?]
Sunday Cup                               Best A-spec Points : 000
```

- Tooltip on Qualifying: leaving without a time means starting last. On B-Spec: starts last, without qualifying.
- The forecast is read from the plan this race will use, and stays the same after Retry.
- The weather is on the course's own line: the course on the left, at the right the hour, the sky and the road in icons. Then two
  arrows and what is to come: rain or snow, with a question mark where it may stay away; a cloud with one where it may stop. Nothing
  there: nothing else is to come. Never minutes or percentages. A race without weather has GT4's own line.

### 6.5 In the race

```
     PENALTY  5                 DISQUALIFIED!
    Track limits             Impact 7.8 g, limit 6 g
```

Reasons: Track limits, Contact, Wall, Cone. Nothing about weather is added to the HUD.

### 6.6 Used car dealer

```
Country [All]  Maker [All]  Drive [All]  Sort [Price ^]
+------------------------+------------------------+
| (car)            BEST  | (car)            OWNED |
| CIVIC SiR  '93         | MR2 GT-S  '97          |
| 6,200 Cr   78,000 km   | 7,900 Cr   61,000 km   |
+------------------------+------------------------+
| (car)                  | (car)         SOLD OUT |
+------------------------+------------------------+
```

- From an event, a line above the list names it: "For Sunday Cup". That filter cannot be removed, only left.
- An empty list says why and puts the cursor on the filters.
- Filters and position survive a car's own page and reset on leaving the dealer.

### 6.7 Circuit Experience

```
NO LICENCE                                        3/4
 [map] Autumn Mini   [map] Cape Ring ...
   gold                silver

INTERNATIONAL B                          licence needed
 [dim]               [dim]   In calibration
```

Results:

```
SECTOR 2                       0:18.905
SILVER                    best 0:18.905
Gold in                         -0.166

  Retry   > Next   Replay   Exit
```

- Exit, from the result or the pause, leads past what was won: the page with the new cup and its credits counted into the player's
  money (`RygarPrizeRoot`; a first platinum lap has it too, "Full lap: platinum cup", though it pays nothing), then the car of a
  first platinum lap, then the trial's menu (Start, Next, Exit). Without a new cup it is that menu at once.
- That page looks and counts as the one GT4 pays a race's prize on: the same places and letters, the turning cup of 1st, 2nd or
  3rd place for gold, silver or bronze (azure for platinum, made from the silver one), tens of credits twenty times a second, and
  a button held for hundreds, thousands and more.
- Next appears only if there is a next trial that is open.
- The gap line names the next medal, up to gold. Platinum is never announced: it is hidden, as in 1.3.3.
- Instant restart: hold the button for about half a second (proposed), with a ring filling up. It must not clash with any
  existing control on pad, wheel or keyboard, and can be rebound.

### 6.8 Tips

One short message the first time each feature appears: first event with qualifying, first penalty (shown afterwards, in the
menu), first night race (names the brightness setting), the dealer, Circuit Experience. Only in menus, never on track.
"Reset tips" shows them again.

### 6.9 Artwork and text

- One icon set for the event page, launcher and in-game settings. It is drawn first and approved as a set.
- Works at 4:3 on a small screen: shape carries the meaning, colour only supports it.
- All texts sit in one table with a language column from the start. English is filled in; the mod's Italian, French, German
  and Spanish texts can follow without code changes.

## 7. Order of work

One release. All steps are built; the setting `rygar` was off until the last one.

| Step | Work | Finished when |
|---|---|---|
| 0 | Icon set draft; screenshots of 1.3.3's screens; the mod's data converted into this repository | Approved by the author |
| 1 | Registry and settings schema, Z-tune on top | Every existing test passes, and Z-tune's output files are identical byte for byte |
| 2 | Event identity, arbiters, storage, status | Unit tests cover every event on the disc and in the Spec II image |
| 3 | Payouts, Beginner wear, contact penalties, standing starts | A career race pays, penalises and starts by the rules; all off equals no module |
| 4a | Qualifying, disqualification, track limits with the author's drawn maps | A championship of several rounds works end to end with 6, 16 and 64 cars |
| 4b | Scene groundwork: labels, environment state, light list | Labelled draws are correct on every course; no change to the picture |
| 5 | Rolling starts | No contact before the line on any allowed course, with 6, 16 and 64 cars |
| 6 | Used car dealer, event page row, Buy Used | Bought from the map and from an event, with Z-tune on and off |
| 7 | Circuit Experience | The 25 circuits can be finished from first entry to platinum car; times checked by the author |
| 8a | Time of day, sky, headlights, trackside lights | Six cars at night hold the frame rate on every paved course |
| 8b | Rain, wet road, grip, sound | A replay of a wet race matches the race |
| 8c | Snow, fog, storms, menu backdrops, Arcade choices | All plans of 1.3.3 run |
| 9 | Data mods with switches, launcher pages, tips, [MODS.md](MODS.md) | A sample mod is installed, configured and removed by the launcher |
| 10 | Release checklist | Section 9 |

4a and 4b can go on side by side. 4b starts early because weather carries the most risk and sets the release date.

**Early test for 64 cars at night.** Before 8a is built in full, a prototype draws 64 cars' beams on a heavy course. If it
is too slow, beam levels are redesigned then, not at the end.

## 8. Tests

- **Regression** ([tests/regression](../tests/regression/README.md)): each feature adds a journey, played with the pad, on original GT4, Z-tune,
  and Z-tune with a Spec II image, each with a new and an existing save.
- **Everything off changes nothing**: scripts, tables and a recorded race are compared with and without the module.
- **Races**: [the automation server](AUTOMATED-TESTING.md) places cars, forces contact and steps frames. Used for penalties, impacts, starts and grip.
- **Physics rates**: 60 and 360 Hz give the same penalties and disqualifications.
- **Replays**: car positions at the finish match the race, including after the weather frequency setting is changed.
- **Storage**: quit without saving, full garage, damaged file, module turned off and on again. No reward is lost or paid twice.
- **Pictures**: day, dusk, night, rain and snow on a fixed set of courses, in each preset, single and triple screen.
- **Limits**: a clean lap by the game's driver on every paved course gives no penalty.

## 9. Release checklist

Without a beta, this list replaces outside testing. All of it has to be true. Ticked: seen by an automated test on Linux, on
2026-12-21 and 22 ([tests/rygar](../tests/rygar/README.md)).

- [x] Every automated test passes on Linux
- [ ] and on Windows
- [ ] The author has played a full Beginner championship, an endurance race, and all 25 Circuit Experience circuits
- [ ] A pad, a wheel, VR and triple screen have each been used for a night race in the rain
- [ ] No unfair penalty in ten races on different courses, judged by a person
- [ ] Unlit corners are drivable at the default brightness
- [ ] The heaviest scene (64 cars, night, rain) holds the frame rate on the agreed PC at Medium
- [x] Turning everything off returns a normal game with the same save
- [x] An existing career, and one in the middle of a championship, continue correctly
- [x] Every icon and sound has a recorded source (appendix B)
- [x] README, MODS.md and the launcher's texts describe what is shipped

## 10. Open points

### 10.1 For the author

1. **Rules in mod events and the Synthesizers** (table in 4.5). Mod events: as proposed, confirmed. The Synthesizers have every rule
   of the mod, as the author asked after playing them.
2. **Drawn limits for more layouts.** 27 of the raced layouts have them. The rest use the automatic map, or none.

### 10.2 For the maintainer

1. Z-tune's tables moving behind the registry (step 1).
2. The reference PC for the frame-rate goal.
3. Whether the event garage filter becomes a shared feature.
4. The launcher status file, and the "Built in" card in the Mods tab.

### 10.3 Technical

- Retail counterparts still to find: pace limiter, lap release, smoke emission.
- Whether contact strength per tick means the same at 360 Hz as at 60 Hz.
- Whether GT4's licence flow takes a sector on every course and a ghost at 360 Hz. A small prototype opens step 7.
- Results screens and championship tables with more than six cars.

### 10.4 Main risks

| Risk | Answer |
|---|---|
| Weather delays the whole release | Groundwork starts at step 4b; steps are merged as they finish |
| 64 cars at night are too slow | Prototype before 8a |
| Z-tune and Rygar Edition edit the same menus | One registry with a fixed order; both combinations tested; failures reported |
| Unfair penalties | The author's drawn limits (5.3), automatic clean laps, playing |
| Menus rebuilt from memory differ from 1.3.3 | The author supplies screenshots and approves each screen |
| No beta | Section 9 |

## Appendix A. Where the PS2 mod hooks, and where that is in retail

Measured with `tools/elf_diff.py`: retail's unpacked core against Spec II 1.10's executable, both from the user's own images. The
similarity is of whole functions. A low value means the function was changed in between, so the exact place must be read
before anything is built on it.

| Spec II | Purpose | Retail | Similarity |
|---|---|---|---|
| 0x10FE78 | Single event menu | `func_001141C8` | 1.00 |
| 0x10FF00 | Prepare an attempt | `func_00114250` | 0.92 |
| 0x113700 | Championship menu | `func_00119890` | 1.00 |
| 0x118C30 | Quick race object | `func_00127E60` | 0.81 |
| 0x280680 | Qualifying controller | `RaceFreePractice__structor_0` | 1.00 |
| 0x282380 | Race controller | `RaceGTmode__structor_0` | 1.00 |
| 0x283228 | Clear lap records | `func_003BB858` | 1.00 |
| 0x222608 | Best lap | `func_0035E3F0` | 1.00 |
| 0x2869B0 | Move a car in the grid | `RaceOrganization__movePosition` | 0.67 |
| 0x20F230 | Course set-up | `func_0034C7E0` | 0.86 |
| 0x2269F0 on | Place a car | `func_00363B10` | 0.56 |
| 0x21BC04 | Rolling release | `func_00358608` | 0.48 |
| Prize (row fields) | Prize for a place | `func_004475A8`, `MRaceData__getPrize`, `MRaceData__getPrizeGC` | read, not compared |
| 0x2D6920 | Rival's line choice | `func_00463C28` | 1.00 |
| 0x2D7560 | Rival's target | `func_00464868` | 0.26 |
| 0x2D7740 | Rival's line | `func_004649F0` | 1.00 |
| 0x2D7E80 | Rival's frame | `func_00465078` | 0.62 |
| 0x2232E8, 0x223300, 0x223308 | Penalty start, read, tick | `AutomobileSetCrashPenalty`, `AutomobileGetCrashPenalty`, `func_0035FC68` | 1.00 |
| 0x2233D0 | Contact penalty | `DynamicsConductor__issueCrashEvent` | 0.45 |
| 0x213188 | Cones | `func_00350530` | 0.62 |
| 0x208008 | Accepted surface | `func_003F4EA0` | 1.00 |
| 0x22A1D0 | Order of the cars | `DynamicsConductor__ComputeStandings` | 0.81 |
| 0x1C2FEC | Penalty message | `RaceDisplay__update_automobile_message` | 1.00 |
| 0x2048B0 | Finish a car | `func_00343D78` | 0.61 |
| 0x221C60 | Race event | `func_0035DF80` | 1.00 |
| 0x2144E8 | Tyre curve | `func_00351850` | 1.00 |
| 0x223B00 | Surface sounds | `func_00360348` | 1.00 |
| 0x1FAA20 | Course loaded | `func_003E4DD0` | 1.00 |
| 0x2F1460 | Day or night model | `func_004513B8` | 1.00 |
| 0x29D210 | Draw the course | `CourseData__render_course_2` | 1.00 |
| 0x1EE370 | Draw the scene | `RacePS2Base__render_reflection` | 1.00 |
| 0x30DEE0 | Race record | `func_00430D20` | 1.00 |
| 0x306C58 | Race label | `SPEC_DATABASE__RaceSpec__getRaceLabel` | 1.00 |
| 0x20DA78, 0x20DC18 | Pace limiter | not found | |
| 0x208988 | Lap release | not found | |
| 0x1FC6C0 | Smoke emission | not found | |

Data, compared file by file:

| | Result |
|---|---|
| Course files | 100 of 110 identical. 9 more have the same collision mesh. `nurburgring` differs, so its maps are made anew |
| Race table | Same row of 151 bytes, same columns |
| Race labels | 709 retail, 725 Spec II, 535 in common |
| Not on the retail disc | `am_fourcyl`, `am_sixcyl`, `am_wagon` and others, which Z-tune adds from a Spec II image |
| Rounds | Sunday Cup and the FF, FR, MR and 4WD cups have 5 on retail, 3 in Spec II |

## Appendix B. What is reused

| From the mod (v1.3.3) | Use |
|---|---|
| `rygar_weather_plan.c`, `rygar_weather.c`, `rygar_weather_catalog.h` | Adapt: planner, odds, calendar |
| `rygar_grip.c` | Adapt: formulas |
| `rygar_dq.c`, `rygar_qualify.c`, rules in `rygar_hook.c` | Adapt: behaviour and constants, on retail functions |
| `rygar_circuit*.c`, `game/circuit-experience*.json` | Adapt: data, medals, flow table |
| `generate-road-maps.py`, `prepare-weather-courses.py` | Adapt: run on the player's disc at first use |
| Tests in `native/tests` | Use as descriptions of the expected behaviour |

| From the mod (after v1.3.3) | Use |
|---|---|
| `game/tracks/*.json`: `road` (27), `lights` (70) | Convert to this repository's data files |
| `game/lamps.json` | Copy: names, places and colours. The models come from the player's disc |
| `scripts/track_studio/rules.py`, `WheelRule` | Adapt: the four-wheel rule |

| Not used, or only looked at | |
|---|---|
| `rygar_night.c`, `rygar_wet.c`, `rygar_weather_render.c`, `storm/` | Reference for the look only |
| `rygar_module_loader.c`, `rygar_inflate.c`, `rygar_split_fep.c`, `rygar_framebuffer.S`, `rygar_rolling.S` | Not used |
| `rygar_game.h` | Not used: Spec II addresses, and names from GT4Hooks |
| `mod/gt4-custom-campaign/` | **Not read, not used**: derived from OpenAdhoc |

What each finished file here comes from:

| File | Origin |
|---|---|
| `src/game/include/rygar_weather.h` | Planner, odds and grip adapted from `rygar_weather_plan.c`, `rygar_weather_render.c`, `rygar_grip.c`. Compared over 420,000 plans: identical |
| `src/game/runtime/rygar_weather.c`, `rygar_scene.c` | Written for this port, on retail GT4's functions |
| `src/hal/rygar/weather_data.h` | The hour and length of each event, from `rygar_weather_catalog.h` |
| `src/hal/rygar/car_lamps*`, `lamp_heads.h`, `lamp_models*` | Written for this port: read out of the disc's own models when they are loaded. No model or picture is shipped |
| `src/hal/rygar/road_data.h`, `light_data.h` | `game/tracks/*.json` and `game/lamps.json`, the author's drawings, converted by `tools/rygar_data.py` |
| `src/host/envlight*` | Written for this port. No part of `rygar_night.c`, `rygar_wet.c` or `storm/` |
| `src/hal/rygar/storm_sound.h` | Rain, wind and thunder are made by the code itself: no recording |
| `src/hal/rygar/dealer*`, `event_page*` | Written for this port, on the disc's own pages and scripts; what they do is the author's own design (`docs/usato.md` and screenshots of 1.3.3) |
| `src/hal/rygar/circuit_data.h` | `game/circuit-experience*.json`, converted by `tools/rygar_circuit.py`: circuits, sectors, medal times, cars, prizes |
| `src/hal/rygar/circuit*` (the rest), `src/game/runtime/rygar_circuit.c` | Written for this port on GT4's licence pages, records and ghost. The gates, the cup and the medals are made from the disc's own models while the game runs |
| `src/game/include/gearbox.h`, `src/game/runtime/gearbox.c`, `src/hal/rygar/gearbox*` | Written for this port ([GEARBOX.md](GEARBOX.md)); how it behaves goes by the documentation of BeamNG.drive, with none of its code or data. Which car has which gearbox: [car-gearboxes.csv](car-gearboxes.csv), looked up for this |
| `src/hal/rygar/tips.*`, `src/hal/mod_switches.h`, `src/hal/data_mods.cpp` | Written for this port |
| `assets/rygar/*.png`, `src/hal/rygar/icons.h` | Drawn by `tools/rygar_icons.py`, written for this port |

Before a file is adapted, its origin is checked line by line for anything from GT4Hooks or Spec II, and noted here.
