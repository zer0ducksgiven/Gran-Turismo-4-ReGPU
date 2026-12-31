# Vspec: Spec II's features in the native GT4 build

Working codename: **Vspec**. Written 2026-12-14. Status 2026-12-15: started, on the branch `vspec`.
Everything is behind one switch, `vspec` in gt4.ini (off by default; Options > ReGPU > Enhancements > Vspec).

What runs so far: the table overlay (F1: `src/hal/vspec.cpp`, our edits in `vspec_tables.h`), a patcher for GT4's menu scripts and
layouts as they are read (`src/hal/vspec_script.cpp`, a small part of F4), and rows 7, 9 to 15, 20, 21, 25 to 27, 42, 52 to 56, 58, 59 and the 1,000 miles part of 23.

Goal: one build (our native port of retail 1.01, SCUS-97328) that does what Spec II 1.10 does, so that the
separate `gt4pc-specii.exe` can be dropped. This replaces the advice in SPEC-II-PLAN.md sections 2 and 6.

## Piracy is not tolerated

Vspec ships nothing taken from another game. This is a fixed rule (user, 2026-12-14), and it is why Spec II's new engine
sounds are not in Vspec. The notice below goes in the README, the release notes and the in-game Vspec page, from the first
version that carries the name:

> **Why doesn't Vspec have Spec II's engine sounds?**
> Vspec does not include content taken from other games. Spec II's developer has said its new engine sounds come from a mixture
> of games, including newer Gran Turismo and Forza titles, so we left them out. Vspec uses the sounds on your own GT4 disc,
> and only adds audio we made or have permission to use.

Before it is published, somebody must open the GTPlanet post (thread 413859) and confirm the wording: we have only seen it
quoted in search results. Every asset added to Vspec needs its source and permission written down.

## Ground rules

- We write our own version from Spec II's **public feature list**. We do not copy its scripts, tables, art, text
  or sounds, and no AI reads its source or OpenAdhoc (SPEC-II-PLAN.md has the authors' statements).
- The numbers (event line-ups, prizes, stock lists) are therefore ours, and will differ from Spec II's.
- One exception, by the owner's decision (2026-12-15): the car corrections (row 41) are Spec II 1.10's numbers, as the public
  sheet "GT4 SpecDB NTSC-U Car Data Summary" lists them (tab "Spec II 1.10 Changes"; it says nothing about reuse).
- Rows marked **P** are somebody's recorded or hand-made content. They need that person's permission, or our own replacement.
- Spec II's author has said they will not support a mod made by pointing an AI at their code. Owner's decision (2026-12-20):
  the mod is published as Z-tune and described as a Spec II remake, with no credits to Spec II's team.

## What the retail disc gives us (measured from our ISO)

| Finding | Why it matters |
|---|---|
| Cars, engines, gears, tyres, wings, events and rivals are plain tables in `specdb/GT4_US2560` | Most balance and event changes are table edits made as the file loads |
| 722 car records, but 804 US car names and 807 car models | Some extra cars are already on the disc and need records, not models |
| **85 complete car models have no car record** (menu and race model each, seen in the game 2026-12-16 for 35 of them): other regions' cars, left on the US disc. All 82 nameless-record cars below fit among them | The extra cars need records, not somebody else's files. See "Hidden cars" |
| The `Mini Cooper 1.3i '98` is there whole: model `rov10001`, name, parts list, logo and picture | Needs a record |
| 82 cars (the Mini, S2000s, RX-7s, Altezzas...) have a name and a parts list but no record, and the parts on the list are not on the disc (`tools/specdb_hidden.py`) | Each needs a record, a sibling car's parts and the right model |
| No model on the disc: MX-5 '05 (no trace at all), Lexus IS200 GT-1, Hyundai Click, Vauxhall Astra race car (a logo and a thumbnail only) | Left out, unless the user's own disc of another region has them |
| 710 event rows, 58 allowed-car lists, 34 mission rows | Missions 35-40 have no rows: they have to be written |
| 100 US used-car lists, as small scripts | Stock can be swapped when a list is read |
| No Valencia among the 104 course names | Needs a Tourist Trophy disc and a course conversion |
| Car names in 9 languages, but menus in US English only | Other menu languages need a PAL disc |
| Menus are v5 scripts: gtmode 997 KB, arcade 380 KB | We can read them but cannot yet write them |

## Hidden cars (2026-12-16)

Looked for because nothing may come from another game or another person's files: what is not on the user's own disc stays out.
`car/menu` and `car/lod` have 807 models; the 722 car records use 722 of them. The other 85 are the cars other regions got:

| Maker | Models without a record |
|---|---|
| Vauxhall | vxhl0002 Calibra race car, 0003 Corsa, 0004 Tigra, 0005 VX220, 0006 VX220 Turbo, 0007 Vectra |
| Toyota | toyt0018 GT-ONE (Esso), 0019 Aristo 3.0V, 0020 Aristo V300, 0021 bB, 0024 ist, 0031 MR-S, 0035 Esso Supra, 0038 Soarer 430SCV, 0041 Aristo Vertex, 0052 MR-S, 0057 Soarer 2.5GT-T, 0059 to 0061 Altezza (sedan, Gita, sedan) |
| Others seen | rov10001 Mini 1.3i, hydi0001 Hyundai Coupe, chry0003 Viper GTS-R Oreca, peug0002 206 Rally Car, re__0010 to 0013 the Lutecias, hond0020 HSC, hond0053 and 0056 S2000, mazd0085 and 0088 Roadster '04, mits0003 GTO, niss0001 240ZG |
| Not looked at | 50 more Hondas, Mazdas, Mitsubishis and Nissans: by their count and the disc's names, the Japanese S2000s, RX-7s, Roadsters, GTOs, Z cars, Silvia and so on |

Nearly all are a US car under its home name and badge. New to a US player are the Mini, the Altezza Gita's and the Vauxhalls' badges, and the
two Esso cars' paint. No paints are hidden: each car's record lists as many as its model has.

How it was looked at: a copy of `american_StrDB.sdb` in a mods folder with the Mazdas' model codes changed, and a walk through the Mazda showroom.

**In the game since 2026-12-16** (13 of them): the six Vauxhalls, the Mini 1.3i, the three Altezzas, the Esso Supra and GT-ONE, the Hyundai Coupe.
Their records are in the tables with Vspec off too, though no showroom sells them then: a save with one in its garage crashed at loading without them.
For the same reason such a save does not open in versions before this one; that belongs in the release notes.

## Foundations, to build first

| | Piece | What it is | Size |
|---|---|---|---|
| F1 | Table overlay | Changes SpecDB rows as they load, from our own text files; also adds rows | M |
| F2 | Vspec save file | A file beside each memory card, as `cheats.ini` is: seeds, new events, extra settings. The GT4 save stays valid | M |
| F3 | Script and menu hooks | Extends the ReGPU Options method (layout patched at read, natives in C) to GT Mode screens | L |
| F4 | Script writer | Our own v5 assembler, for changes hooks cannot make. Start only if F3 proves too weak | L |
| F5 | Second-disc reader | Reads content from the user's own PAL, Korean or Tourist Trophy disc | M |

## Feature list

Size, as a judgement and not a measurement: **Done** · **S** up to a day · **M** a few days · **L** one to three weeks ·
**XL** longer, or may not work. "Needs" names the foundation.

### Driving and options
| # | Feature | Size | Needs | Notes |
|---|---|---|---|---|
| 1 | GT3 chase camera | Done | | |
| 2 | Race length multiplier | Done | | In Options, 1.25x to 10x; not on the Entry button as in Spec II |
| 3 | Show or hide each HUD item | Done | | |
| 4 | Look back in every view | Done | | Right stick |
| 5 | Better 16:9 | Done | | Ultrawide too |
| 6 | Remember 480p | Done | | Does not apply: we draw at any resolution |
| 7 | Trigger sensitivity | **In** | | Throttle and Brake trigger rows (Quick, Linear, Gentle, Very gentle): a curve on each trigger's travel; works with Vspec off too |
| 8 | Analogue or digital gauge in all views | Dropped | | Not needed: the Race gauge option already gives custom gauges (user, 2026-12-15) |
| 9 | Global ASM and TCS setting | **In** | | From master's race options: Driving aids (Original, TCS only, Off) on the Races page; licences and missions too |
| 10 | Turn off roof, bonnet and interior views | **In** | | GT4 has bumper (view 0), bonnet (1) and chase (2): Bumper, Bonnet and Chase view rows on the Cameras page; a view switched off gets its own Select press, and with the chase view off Ultracam takes its place |
| 11 | Shift on R3 up/down | **In** | | Stick shifting on the Cameras page, off by default: one gear a push, through GT4's own shift function whatever the buttons are; left and right still looks |
| 12 | Arcade lap limit of 99 | **In** | | GT4 stops at 50. Options > Arcade and 2 Player |
| 13 | Power limits include the exact value | **In** | | GT4 compared the limit in PS with a car's PS, but the garage and tune shops wrote that PS number as HP, so a "495HP" car was refused by "493HP or over". Both are now in the unit shown. The only event with a limit is the Supercar Festival; tested on the Sunday Cup with a limit put in for the test |
| 14 | No bumper-camera lean, no crash blur | **In** | | Bumper view lean and Crash blur on the Cameras page. With the lean off the view rolls with the road only, so banking still shows |
| 15 | Wider Monitor sliders, hidden options shown | **In** | | GT4 hides two pages behind buttons on controller 2. Secret is shown as Arcade Limits (favorite cars, registered courses, opponents or one maker in Arcade), with Course Registration next to it. Monitor only describes a TV's shape, which follows the window here: left out. The maker limit closes GT Mode while it is set, by GT4's own design |
| 16 | More menu languages | L | F5 | Text from the user's PAL disc; fonts and layout to check |

### Career rules
| # | Feature | Size | Needs | Notes |
|---|---|---|---|---|
| 17 | All Arcade cars and tracks from the start | Done | | A launcher cheat per card; check that Citta di Aria races |
| 18 | Pass licences without driving | Done | | Launcher cheat; add missions (S) |
| 19 | Start with 10,000 Cr | Done | | GT4 1.01 already does (config-main's script); seen in a new game |
| 20 | Extreme Events at International B, Endurance at 20% | **In** | | The refusal messages too, in English |
| 21 | Rigidity Refresher at 25% of value, 35,000 cap | **In** | | Of the price the car sells for; the cap and a completed purchase are not tested |
| 22 | Enter finished events with any car | **In** | | Once every race of the event is won. The tires its road needs are still asked for (that part is not tested in game) |
| 23 | Shorter "1,000 miles!", fewer repeat laps and races | **In** | F1 | 1,000 miles and the Formula GT championship (15 races of some 300 km) are a third of their length. No other event outside the endurance races is near them; races are not taken out of championships |
| 24 | Changed tracks, prizes and entry rules in events | M | F1 | Edits are quick; choosing and testing them is the work |
| 25 | Road cars start on road tyres | S | F1 | **In.** N3 when a car enters the garage; S2 is then bought at the tune shop. Done to the car, not to the tables, so Arcade, licences, missions and rivals keep GT4's tyres |
| 26 | Dirt and snow tyres for rally cars | S | F1 | **In.** The 32 race cars with dirt tyres among their parts own a set of each from the start |
| 27 | Used-car stock changes | S | F1 | **In.** Our own choice of 54 older cars (src/hal/vspec_used.h); everyday cars make room about every other week |
| 28 | Dealership discount weeks | **In** | F3 | Every week of the calendar three makers sell their new and classic cars for a fifth less; 30 makers, so each has its turn every ten weeks (gt4_vspec_sale_price). The price comes from MCarData::GetPrice, so the showroom, its window and the payment agree. Home names the three makers, a town says so under a maker's name, the showroom shows the usual price next to the new one. Used car lots and what a car sells for are as they were |
| 29 | Prize-only cars can be bought once earned | **In** | F3 | 31 of the 32 prize cars no GT4 shop has are in their maker's new car showroom, last in the list, at the disc's price, once their event is won or one is in the garage (the licence and mission prizes: only the garage, or with the randomizer the prize given). Not in: the Formula Gran Turismo (its maker has no showroom). The plain Ford GT is always there. 116 more prize cars stand at their maker's from the start, which GT4 marks as not for sale (the Suzuki CONCEPT-S2): they can be bought once earned too, and Nike's dealership is there once its car is. The 37 prize cars GT4 has no price for (RX-8 prototypes included) cost what cars of their power do, as the Championship Builder values them GT4_VSPEC_EARNED=1 has them all |
| 30 | Full Restoration (condition, mileage, engine) | **In** | F3 | A sixth thing at GT Auto: engine, oil, body and dirt as new and 0 miles. It costs a quarter of the car's price, 10,000 Cr. at least: a car sells for a quarter of its price and less with mileage, so restoring never earns money. Tested: a worn Skyline GT-R went from 319 to 326 HP |
| 31 | Repaint at GT Auto | **In** | F3 | A Paint Shop at GT Auto, 5,000 credits: the wing shop's page with the car's own paints in a row, shown on the car as you go through them. Warns before a special (prize) paint goes, since the shop cannot paint it again. Cars sold in one paint (201 of 722) cannot be repainted. Its scripts are written as text: the small compiler in src/hal/vspec_script.cpp (Compiler, FunctionText, InsertText, AddFunctions) is there for more pages |
| 32 | Maker and tuner wheels at GT Auto | **In** | F1 F3 | Maker Wheels on the Wheel Shop's first page: 77 makers' logos, then their wheels, 494 in all (src/hal/vspec_wheels.h), 500 credits as any other. 424 of them the game sells only among the day's used wheels and 70 nowhere. Each car model names its own wheel, so a wheel is called after its car, in Today's Special and the diary too; those without a US car get a number (Mazda 18). Left out: 111 wheels with a picture but no row in the WHEEL table, which a save cannot hold, and 350 models without a picture |
| 33 | Rebalanced licences and missions | S | F1 | Only if wanted: Spec II did it for different physics |

### New things to race
| # | Feature | Size | Needs | Notes |
|---|---|---|---|---|
| 34 | Prize car randomizer | **In** | F2 | By a seed, any text, set in the launcher (Enhancements, Vspec; gt4.ini random_seed, random_prizes), not by the profile's name as in Spec II. Options, ReGPU, Enhancements, Prize cars: Original or Randomized. The cars of the 144 events, and the 23 of the licences, missions and game completion, are dealt out again: the same seed gives the same list, every car can still be won, none stays at its own event. Takes effect on leaving the Options. Event pages, the prize screen and the earned cars on sale (29) follow it. The events are drawn first, so a seed's cars for them did not change |
| 35 | Track randomizer | **In** | F1 | By the same seed (gt4.ini random_tracks). Options, ReGPU, Enhancements, Event tracks: Original or Randomized. The 447 races of the events are dealt GT4's 59 tarmac circuits for six cars, each used 7 or 8 times: the same seed gives the same tracks, no race keeps its own, no event goes to one place twice, and the laps change so that a race is 0.67 to 1.6 times as long as it was. Takes effect on leaving the Options; event pages, previews, championships and replays follow. Keep their tracks: the endurance races and special conditions (named after them), Like the Wind, licences, missions, practice. Real Circuit Tours stays on real circuits (src/hal/vspec_tracks.cpp) |
| 36 | Event Synthesizer | **In** | F2 F3 | Our own design (2026-12-18), from Spec II's public changelog only: a place of its own at the World Map's top right (a hall model of the game's) opens our page (course or Random, 1-99 laps, difficulty 1-10, opponents like your car or any class). Its race is a mod event's row filled in as the game copies it (course, laps, grid, tyres, drivers' skill, prizes by length and level); opponents are GT4's stock ones nearest your car's power to weight times the level's factor (src/hal/vspec_synth.cpp, tables by tools/vspec_synth_gen.py). Dirt, snow and rally stages are two-car races. Its event is in no hall (a list of ours, EventData::SynthEvents; backing out goes to the map); the event page's heading is the Beginner Hall's, as the disc has no other. Results stay out of the save (modevents.ini) |
| 37 | Its extras: mixed-class AI, 2-car races, Las Vegas drag | **In** | F2 | Opponents "Any class" mixes road and race cars; dirt, snow and rally courses are 2-car races; the drag strip (course lasvegas, on the disc in one 1-car race) is a Course choice next to Random: 2 cars, one run, prize for a quarter mile, never picked by Random (2026-12-18) |
| 38 | 15+ new events | Dropped | | Not copied from Spec II (user, 2026-12-16): we design our own later, and event mods can add any |
| 39 | Driving Missions 35-40 | Dropped | | As 38: our own later, or from mods |
| 40 | Circuit Valencia | XL | F5 | Tourist Trophy's course format against GT4's is not tested |

### Cars, parts and sound
| # | Feature | Size | Needs | Notes |
|---|---|---|---|---|
| 41 | Corrected weights, balance, grip, downforce, torque, flywheels, engine braking | **In** | F1 | 185 cars (src/hal/vspec_cars.h), with Spec II 1.10's numbers from the public sheet; each is set only where the sheet's old number is the disc's. The sheet has no torque curves: ours are drawn to its peaks, and the US GS 300s and SC 300 have the non-turbo 2JZ-GE of the IS 300 and the Supra SZ-R. Not done: the Pennzoil GT-R's new curve (only "changed", same peaks) and three cars that the US tables lack. Replays carry a tag; one without it (GT4's licence and title demos, older saves) gets the disc's numbers, so it drives as recorded. A garage car keeps the downforce it was bought with. GT4_VSPEC_CARS=0 turns the changes off |
| 42 | No-stripe Ford GT on sale | **In** | F1 | In Ford's new cars after the striped one, at the same price; bought in the game. An edit of the dealer list, not of a table |
| 43 | Vauxhalls | M | F1 F2 | On the retail disc: Calibra race car, Corsa, Tigra, VX220, VX220 Turbo, Vectra. Each is the twin of an Opel that has a record, so its parts can be the Opel's; the names are ours to add. The Astra race car has no Vauxhall model. **DONE 2026-12-16** (src/hal/vspec_hidden.h): all six at their own dealership in the British showroom, with its tune shop, paints, own descriptions. All can be bought, the Calibra too (its Opel twin is a prize) |
| 44 | Mini 1.3i, no-stripe FPV GT, regional Altezzas | M | F1 F2 | Mini and all three Altezzas (RS200, AS200, Gita AS300): models, names and parts lists on the disc, records not. All 13 FPV GT paints have stripes: a plain one would be a paint of our own, with the stripe in the body's colour. **Mini and Altezzas DONE 2026-12-16: the Mini is on the Mini Marcos's engine and axles with its own size, weight and power; the plain FPV GT is open** |
| 45 | MX-5 '05, Korean Hyundais, IS200 GT-1, Esso variants | M | F1 F2 | On the disc: the Esso Supra, the Esso GT-ONE and the other Hyundai Coupe (Coupe FX / Tuscani). **Not on it, so left out** (user, 2026-12-16): MX-5 '05, IS200 GT-1, Click. **The three on the disc DONE 2026-12-16** |
| 46 | Extra colours | M | F1 | Paint data is inside each car model |
| 47 | Rear wings for 8 more cars | M | F1 | Wing position has to be right on each car |
| 48 | AWD swaps, superchargers, turbos for listed cars | M | F1 | **Superchargers DONE 2026-12-16** (src/hal/vspec_super.h, our own choice): 110 road cars, mostly ones GT4 has neither a turbo kit nor a supercharger for (every NSX, M3, G35, Golf R32), and some fours often fitted with one (S2000, Type R, Elise). Each is GT4's own part of a like engine, at its price. The shop takes a car's parts from the disc's CARS/ file (func_00449E10), so the part is added there too. **Turbo kits DONE 2026-12-16** (same file): stages 1 to 3 for the 127 tunable road cars GT4 sells none for, each GT4's own kit of an engine in the same class, with full boost where the car's own engine has its most torque. **More displacement DONE**: GT4's one part, sold for the Skyline GT-Rs, some Civics and a few minis, is now there for every tunable car but the rotaries. The disc has turbo exhaust sounds only for engines it sells kits for: 67 of the 127 keep their ordinary exhaust sound (func_003923D0). **Missing parts DONE 2026-12-17**: sports and racing intercoolers for every car with a turbo kit or supercharger to buy (GT4 sells them only to 183 cars, most with a factory turbo; with Vspec on they do nothing without boost), dirt and snow tires for the 41 road cars without, nitrous for the 300C, Eclipse GT, Spirra and Alfa GT. All are the disc's own rows, so such a save loads in any version. **Super-close gearboxes DONE 2026-12-17**: for the 146 road cars sold only a close one (every NSX, M3, Viper, S2000, Miata): the car's own close box two steps closer, as GT4's own are, at its price. **Stage 3 engine tuning DONE**: for the 11 road cars GT4 stops at stage 2 (WiLL VS, Corolla RunX, Prelude Si VTEC, Elise 190 and 111R, ...), their stage 2 with that step again and a fifth more, 65,000 Cr. Suspension stage 4 is not a shop part (the shop has three slots), so it stays as it is. **Ordinary parts for 12 tuned and rare road cars DONE**: the Spoon, Opera and Nismo Z-tune cars, the Callaway C12, Saleen S7, Cizeta V16T, VW W12 and Acura HSC could not buy some of weight reduction, port polish, engine balancing, racing chip, clutch and flywheel; now they buy their twin's (S2000, Fairlady Z, Civic and Integra Type R, Corvette Z06, Ford GT, Zonda), disc rows at the twin's prices. The one-make cup cars and the Daihatsu Midget are left as they are. **AWD conversions DONE 2026-12-17**: the 370 two-wheel-drive road cars (race, cup and LM versions left out, also the JGTC, DTM and rally cars whose labels do not say so, and the three-wheeled Midget) can buy one, 25,000 Cr., on the Other page, named "AWD Conversion" with our own text in the shop and its buying dialog (GT4's VCD part underneath; four-wheel-drive cars keep "VCD Controller"): a new DRIVETRAIN stage 1 row, the car's own with both axles driven, 10 to 50% to the front, 35 to start with. A physics trace shows the front wheels driven. In Car Settings it is GT4's own Variable Center Diff, "Control", with its Front wheel distribution slider from 10 to 50 (checked). Such a save loads with Vspec off, not in older versions. **Limited-slip differentials and driveshafts DONE 2026-12-17**: 16 tuned and rare road cars (the Spoon, Opera, Amuse, Trial and Nismo cars, the Cizeta, Saleen, W12, Cien and Trueno Shigeno) had only the full customize LSD; now they buy their twin's 1-way, 1.5-way and 2-way ones, and the five front-engined, rear-driven ones the carbon driveshaft. Disc rows, so such a save loads in any version. Tested: an Opera S2000 bought both and raced. Also racing brakes, port polish, balancing, chip, clutch, flywheel and weight reduction where three more lacked them: the Cadillac Cien, the Ford GT concept and the Trial Celica (the Spoon Fit is a race car: left out). Close and super-close gearboxes, their twin's, for six that had only the full customize one: the Z-tune, Trueno Shigeno, Saleen S7, Cizeta, W12 and Cien |
| 49 | Spec II's new engine sounds | **Excluded** | | Taken from other games, by the developer's own account. See below |
| 49a | Better-matched engine sounds from GT4's own recordings | M | F1 | Our own choices: give cars a more fitting sound the disc already has |
| 50 | Transmission and tyre-skid sounds | M | P | Not Spec II's files, whose source is unknown. Only our own or freely licensed samples |

#### Why the engine sounds are excluded (decided by the user, 2026-12-14)

- In GTPlanet's "Gran Turismo 4 Modding Discussion" (thread 413859), the developer is reported as saying the sounds come from a
  mixture of games, including newer Gran Turismo and Forza titles. We read this through search results: the site blocks automated reading.
- Spec II's site calls them "new recordings" and names no source.
- On the disc, 413 distinct engine sound files are not in retail, the beta or Prologue. 291 of them share no audio we could match with
  those discs; the other 122 rearrange original samples.
- We did not trace any single sound to a particular game. Do not ship, convert or read these files from a Spec II disc for Vspec.


### Car descriptions: Spec II's are GT5's (checked 2026-12-15)

- The Spec II 1.10 disc has 489 description files. Compared by runs of eight words with the Gran Turismo Wiki's transcripts of
  Gran Turismo 5's in-game texts, 375 share at least half of theirs. The two looked at side by side differ only in units and punctuation.
- 94 share less than a fifth: not matched to a source, which does not show that they are original.
- Spec II's credits name nobody for writing them.
- The wiki's CC BY-SA covers what its editors write. The transcripts are Polyphony Digital's and Sony's text, which the wiki cannot
  license, so they stay out of Vspec wherever they are copied from. Facts (years, engines, race results) are free to use in our own words.
- GT4 itself has a place for a description: the line at the bottom, in the garage's car view, for a used car, and for a new car once its color is picked. Only the Japanese and Korean versions have any (picture sheets); Vspec fills it.

### Menus
| # | Feature | Size | Needs | Notes |
|---|---|---|---|---|
| 51 | R3 zoom in dealers and garage | Done | | Plus free turning |
| 52 | L1/R1 jump by 10 | **In** | | With Vspec on, L1/R1 move ten places, stopping at the ends: sliders (mSliderBar), select-box lists such as dealer cars and courses (mSelectBox), and focus lists such as option rows (the root window, along the last arrow axis). Only where the page does not use L1/R1 itself |
| 53 | Fixed car names and spacing | **In** | | 102 names, by rule (runs of spaces, a space before the year, the maker twice) and 8 slips of our own finding; gt4_vspec_car_name |
| 54 | Gear chart lines at 100 km/h | **In** | | Upright lines at 100, 200, 300 km/h in the Gear Ratios chart (its x is speed in m/s / 100), up to the top gear's speed; with Vspec on |
| 55 | Confirm before Replay Theater | **In** | | GT4's own yes/no dialog; OK and Cancel both tested |
| 56 | Makers A to Z in the garage | **In** | | GT4 orders them by maker number; sorted by label, which matches the names but for a few makers |
| 57 | Version text, week number, extra Home details | Done | F3 | The week is in, after the days on Home: used cars change with it. Under the garage door are your car's power, weight and engine. The version is at the foot of the Quick Menu |
| 58 | Mark cars already owned in dealers | **In** | | "(owned)" or "(2 owned)" after the name, in the showrooms and the used car lists |
| 59 | Count and share of distinct cars owned | **In** | | Game Status, No. of Cars Owned: "3 cars (3 of 721)", of the cars the game sells or gives away |
| 60 | Length, engine type, displacement: show and sort | **In** | F3 | Displacement, Length and Engine (its name, RB26DETT) are in the garage list's two column menus, shown and sorted like GT4's own; also in the garage of 2 Player Battle. Also Year (the model year, GT4's GetModelYear), in both garages, and in GT Mode Mileage (the odometer, as the used car lots write it) and Oil (its life left, 0 to 100%), beyond Spec II |
| 61 | Engine names on the spec sheet | **In** | F1 F3 | See 70 |
| 61a | Power and torque where GT4 shows "----" | **In** | F1 | 18 road cars (Opera, Spoon, Mugen, Z-tune, Trueno Shigeno, Acura HSC, concepts): worked out from the car's own curve up to its rev limit, times its factor, as GT4's own numbers are (the NSX comes to its own 280 PS, 31.0 kgfm); the revs of each where GT4 has the text. The sheets only, not the engine (kShownPower in src/hal/vspec_super.h, made by t/pw.py). |
| 62 | Typical Opponents on event pages | **In** | F3 | Opponents, the last row of an event's page: every car its first race can give you, one a line, from the disc's RACES files. Where an event's races have different lists (some Arcade and mission ones do) only the first counts. Beyond Spec II's list: the row before it names the prize car |
| 63 | Best A-spec points, paint name on the prize screen | **In** | | "Best A-spec: 5 points" on event pages, all the event's races together, once there are any; the paint after the prize car's name, "(Lancia Blue)", where GT4 has a name for it |
| 64 | Shortcuts: L2 GT Auto, R2 Tuner Village, garage buttons | Done | F3 | L2 and R2 on the world map are in, next to GT4's own L1 (Home) and R1 (your car's maker). The Quick Menu opens on Home and in the garage too, in place of extra garage buttons |
| 65 | Quick garage from the restrictions page | **In** | F3 | An event that does not take your car offers your garage, with only the cars in it that the event takes: each is loaded from the save with its tuned parts and goes through the game's own rules (500 cars take about a second). With none, it says so and you stay. Getting in a car there, or leaving it, brings the event's page back |
| 66 | Quick Menu on SELECT | Done | F3 | Our own page in the look of the Wheel Shop: World Map, Home, Garage, Car Settings, GT Auto, your car's maker, Tuner Village, the three used car lots (Historic Showroom, 1990-95, 1996 on), License Center, Options. Opens on the map, Home, the garage list, towns, dealers, GT Auto, used cars, event halls, licences and missions; not in a trade or while picking a car for an event |
| 67 | Longer names, better keyboard | M | F2 | Save field is short; we have PC keyboard entry |
| 68 | Licence rankings menu, mission reward screen | **In** | F3 | The licence pages show your three best times in the test you are at. The prize cars are named before you win them: in the licence hall (all passed, all silver, all gold), at each mission for its group, and in Game Status the next completion prize and the next course by the week |
| 69 | Large brochure dealership layout | L | F3 P | Layout is ours to make; the pictures are not ours to take |
| 70 | Car descriptions in dealers and garage | Done | | A Description button next to Purchase, in the dealers and the used car lots, opens GT4's own message window, made larger, with about 1,000 characters on the car; a car without a text has no button. The button's picture is the garage's clipboard, added to the showrooms' picture pack from the user's disc at the start (VspecVolume). The garage's car view has a shorter text on its bottom line. Our own words, for all 804 cars (src/hal/vspec_about.h), each set read against a second fact-check. Spec II's are GT5's: see "Car descriptions". Beyond Spec II: the engine's name (RB26DETT, 4G63, F20C ...) on the car's data sheet when buying and selling, in the empty half of the heading Engine, and at the top of the Description window (src/hal/vspec_engines.h: looked up on the web, checked against GT4's size, layout and power; a car without a published name shows nothing) |

RetroAchievements version detection is left out: it has no use in a native build.

## Order

1. **Quick wins** (no foundation): 7-15, 19-21, 52, 54-56. A release on its own.
2. **F1**, then the table edits: 23-27, 33, 41, 42, 53.
3. **F2**, then the randomizers: 34, 35.
4. **F3**, then shops and menus: 22, 28-32, 57-68.
5. **Event Synthesizer**: 36, 37.
6. **Extra cars and parts**: 43-48. Then F5: 16, 45.
7. **Open-ended**: 40, 49a, 50, 69, 70.

## Dropping the Spec II build

- **Now:** freeze it. Crash fixes only, no new features.
- **After step 4:** stop shipping it by default; keep the last version as a download.
- **After step 5:** remove `src/specii`, its recompile step and its launcher page.
- **Saves do not carry over.** Spec II careers cannot load in retail GT4. A converter for money, cars and results looks like L
  and has not been studied. Players need to hear this early.

## Not yet checked

- Added rows **work in a race** (2026-12-14): a race ran with a car and an event the disc does not have. A new car also needs rows in
  CAR_NAME_, CAR_VARIATION_ and ARCADEINFO_NORMAL; the overlay copies its source's. Not tested: buying, saving and reloading one.
- How GT Mode finds its events: tables, the script, or both.
- Whether hooks (F3) can add whole screens, or F4 is needed. The Synthesizer depends on the answer.
- What a Tourist Trophy, PAL or Korean disc holds. None has been read.
