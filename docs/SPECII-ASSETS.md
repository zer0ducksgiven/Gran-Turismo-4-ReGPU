# Spec II assets from the user's own image

Optional. With a Spec II image chosen in the launcher, Vspec loads Spec II's engine sounds, its Tourist Trophy
course, its extra events and the cars retail GT4 lacks straight from that image. Nothing from Spec II is in this
repository or in a release; without an image, Vspec runs as it does now.

Spec II's author gave permission (2026-12-19) for this port to recreate Spec II as we see fit. The
OpenAdhoc / GTAdhocToolchain repositories are still not read.

## The image

- Spec II v1.10 is an xdelta patch on the GT4 Online Public Beta (SCUS-97436). Accept the patched image by MD5
  `2c89bc11ccf68dc68f8af39c9e75096a`; anything else is refused with a plain message.
- Its GT4.VOL keeps the beta's files and appends about 1 GB. Its file table (VOL sector 8887) uses retail GT4's own
  scheme (the same key, deflate and XOR as `disc_volume.cpp`), so the port's reader works on it with only the
  table's position changed. Tested offline: 26,891 files (retail 1.01: 18,352; beta: 19,340).
- Some folders are renamed from retail: `sound/*` is `carsound/*`, `specdb/GT4_US2560` is
  `specdb/GT4_PREMIUM_US2560`.

## What Spec II adds over retail GT4 (measured 2026-12-19)

| What | Files | Notes |
|---|---|---|
| Course | `crs/tt_valencia` (3.9 MB) + `.ad` | Valencia, from Tourist Trophy. Needs a course row, logo and picture pieces. |
| Cars | `car/lod/` fpv_0003, hydi0007-0010, lxus0011, mazd0093, peug0013, vxhl0001 | 9 models retail lacks, plus their `car/menu`, `car/open`, pictures, logos and spec rows. |
| Engine sounds | `carsound/engine`: 166 new, 9 replaced | Which car uses which sound is in Spec II's spec tables. |
| Exhaust layers | `carsound/exh0`-`exh3`, about 1,100 each | A sound layer retail's sound code may not play; check before planning on it. |
| Events | 61 new `RACES` rows, changed `RACE` table; new halls (`Race_dodge`, `Race_ford`, `Race_jaguar`, `Race_ruf`, `SpecialCarHall`) and changed ones | Event lists are in Spec II's GT Mode script; races in its spec tables. |
| Spec tables | 625 changed, 94 new rows (`CARS`, `RACES`, ...) | Beta-format tables; compare columns with retail before reading. |

## How it fits the port

- **A second, read-only volume.** `disc_volume.cpp` opens the Spec II image's table beside retail's. A wanted file
  is read from it at run time and served through the same path the `mods` folder uses (files placed past the
  VOL's end), so nothing is written into the user's GT4 folder except an optional cache.
- **Tables** go through the Vspec table overlay (`vspec.cpp`), which already adds rows the game accepts.
- **Events** go through the mod events system (`mod_events.cpp`), the way the Championship Builder's are added.

## Build order

1. Image setting in the launcher and `gt4.ini` (`specii_image`), MD5 check, second volume reader, a `--list-files`
   for it. Done when the port logs "Spec II image: 26,891 files" and can read any file from it.
2. Valencia: course files, course row, logo and picture; on the course screen, in the Synthesizer and the builder.
3. The 9 cars: models, pictures, names, spec rows, a dealer to sell them.
4. Engine sounds: Spec II's sound for each car; then decide on the exhaust layers.
5. Events: Spec II's extra races and halls.

Each step: race check, a test on a card copy, and a check that turning the image off leaves the game as before.

## Done

**1. The image (2026-12-19).** `specii_image=<path>` in `gt4.ini`, or `GT4_SPECII_IMAGE` for test runs. The port
finds `GT4.VOL` in the image's root folder and reads its table at page 8887; anything but Spec II v1.10's 26,891
files is refused ("not Spec II v1.10") and the game runs as before. The check is the file count, not an MD5 of the
whole 3.6 GB image, so start-up stays at about 70 ms. Code: `src/hal/disc_volume.cpp` (`SpecIIImage`, `SpecIIOn`,
`SpecIIFile`). Not yet: a launcher field, and `--list-files` for the image.

**2. Valencia (2026-12-19).** With Vspec on and the image set:
- its files (`crs/tt_valencia`, `.ad`) and loose pictures (logo; map and mini out of Spec II's Arcade course pack)
  are put past the end of the disc's files, as the mods' new files are
- a COURSE row with Spec II's key 177, copied from Tsukuba's, +0x00 (its files' name) set to "tt_valencia" and
  +0x14 to Spec II's 0 (`src/hal/vspec.cpp`, `kSpecIICourse`)
- its five texts (name, caption, short name, title, description) copied from Spec II's own text files into GT Mode's
  and Arcade's, and its name into those of the races it is driven in (`quick-freerun`, `quick-event`, ...; `CopyTexts` in
  `src/hal/vspec_script.cpp`)
- its logo, large map and photo added to World Circuits' picture pack, and the course added to the end of
  `EventData::RealCircuitList` when the course screen opens, with its row in `EventData::CourseEvents`: the course's
  sessions (Practice, Family Cup, Track Meet, Photo Drive). Without the row it has no buttons, and the next press crashed
- in the Synthesizer and Championship Builder course lists, and in their random draws, only when the image is on

Tested: a direct race, and Synthesizer -> Change Course -> World Circuits (R1 to the end) -> Valencia -> race.
The photo on the course screen is Spec II's Arcade picture, so it is framed differently from GT4's own.

In Arcade (2026-12-31): the last of the World Circuits (`CourseData::real_crslist`, 4,005 m and 19.6 m as measured on its road),
with its logo, map and small picture in `projects/arcade/US/CourseRoot.gpb`. The page's background is a still from
`mpeg/main/course.ipic`, which the game keeps whole: Spec II's of Valencia is added to it when it is loaded (`src/hal/stills.h`). The
black margins around it are in Spec II's picture. The course is always open, in GT Mode too: no event of GT4's opens it.

**3. The cars (2026-12-19).** With Vspec on and the image set, the ten cars Spec II has and retail has not:
Peugeot 206 WRC '99 and 905 Evo 1 '92, Hyundai Click Type-R '04, Tuscani and Tiburon Turbulence, FPV GT (no
stripe), Lexus IS200 GT1, Mazda MX-5 GMS '05, Nissan Primera 2.0Te '90, Vauxhall Astra race car
(`kSpecIICars` in `src/hal/vspec.cpp`).
- Their rows in every car and part table (576 rows) are Spec II's own, with Spec II's keys: none is one of the
  disc's, and every table has the same row size in both. Spec II's text files are numbered differently, so the
  texts in ENGINE (+0x00..+0x14) and CAR_NAME are renumbered as Vspec's own; their paints (VARIATIONamerican) too.
- The files they need are served from the image: models, wheels, pictures, their `specdb/.../CARS/` file (two of
  those keys have an unused retail file, which theirs replaces). Their engines sound as the disc's nearest car (4, below).
- GENERIC_CAR +0x14 = 2 (roof always down, the MX-5) is Spec II's own: retail loaded its open model as well and ran
  out of car places. Set to 1; the MX-5 still races with its roof down.
- At their makers' (`SellSpecII` in `src/hal/vspec_script.cpp`), where GT4 would have them: road cars by price, then
  concepts, then race cars; the 905 with Peugeot's legends.
- Arcade shows a car's small picture and nameplate out of its maker's pack (`projects/arcade/US/<maker>.gpb`), not from the car's
  loose files. Those of every car added to its list, Z-tune's and the mods' too, are put in the packs at the start
  (`ArcadeCarPictures` in `src/hal/disc_volume.cpp`).
- Arcade's Favorites are in the save by car. One whose car is gone (no image, no mod) is left out of the page and its count,
  and is there again with its car (`MFavorite__buildLabelList`, `MFavorite__getSize`).
- Tested: each car in a direct race at Tsukuba; the Primera on sale at Nissan's with its price, logo and specs.

**Saves without the image.** The ten cars' rows and files are kept in `specii_cars.bin` beside `gt4pc.exe`, with a copy in
`memcard` beside the cards (2026-12-23), and either is used when the image is not there: a save that has one of these cars
crashes in the garage without them. To move a save to another folder or computer, take the whole `memcard` folder along.

**4. Engine sounds (2026-12-19; out of 0.11.0 and 0.11.1, back in 0.11.2).** With `specii_sounds` (on by default with an image;
`GT4_SPECII_SOUNDS=0` turns it off for a test) every recorded engine is Spec II's. With `specii_sounds`
off, or without the image, Spec II's ten cars take the sounds of the disc's nearest car (`kSpecIICarSounds` in
`src/hal/vspec.cpp`): `specii_cars.bin` holds none of the recordings. Spec II's ENGINE table gives 642 of the disc's 723 engines another sound
number (187 sounds); with the image, those rows take Spec II's number (+0x18), and every sound the cars use is served
from `carsound/` as the disc's `sound/engine/<n>`, `sound/normal0/<n>` and `sound/turbo0/<n>`. Retail's sound plays the
engine layer plus normal0 (turbo0 for turbo engines); many of Spec II's sounds have no such layer, only its exhaust
layers (exh0..exh3) in the same format, so the first one there stands in. Spec II's files take the place of the
disc's under the same number (its 9 replaced sounds). Plain files are read from the image when the game asks for them,
and the image's file list is indexed once by path, so the 734 files add nothing noticeable to start-up.
`specii_sounds=false` in `gt4.ini` (`GT4_SPECII_SOUNDS=0` for test runs) keeps the disc's sounds for the disc's cars.
Tested: direct races with an Audi S3 (turbo), Nissan R89C (turbo, engine and exh3 only), Mercedes CLK race car and
350Z, no crash; a 350Z race recorded both ways had a clear engine in each, Spec II's about 3 dB louder. Not done:
retail plays only two layers, so Spec II's four exhaust layers and its normal1-3/turbo1 are not heard as Spec II has them.

**5. Events (2026-12-19).** With Vspec on and the image set, Spec II's 21 new events (69 races) go into the halls
Spec II has them in: Beginner (Four Cylinder Shootout, Super Wagon Series, Six Cylinder Shootout), Professional
(Concept Car Club, City Slickers, Clubman League, Homologation Heroes), Extreme (Eight-Plus Cylinder Shootout),
Endurance (Trial Mountain 30 Laps, Mid-Field 100 Miles, S.S. Route 5 All-Night, Seattle 100 Miles), Japanese (JGTC
GT300, JGTC GT500), and the dealers' One-make Races: Honda (Beat the Beat), Toyota (Toyota Sports Meetup), and the
dealers retail has no events for, Dodge, Ford, Jaguar and RUF, whose lists are made in the script (each starts with
its `Race_<maker>` picture pack, Spec II's, served as a new file).
- Each race is Spec II's own RACE row under a code of ours (`<xx>_zzs2<series>x_RRNN`), so results stay outside the
  save like mod events' (modevents.ini); +0x10 is Spec II's less ten. The game opens am_sunday_0001's RACES file, and
  the loader then serves Spec II's opponents (its RACES/00000023<key> files).
- Opponents (ENEMY_CARS), their tunes (DEFAULT_PARTS, DEFAULT_PARAM and the Spec II-only parts rows they name) and
  entry rules (ALLOW_ENTRY) are copied with Spec II's keys; 37 opponents in cars this game has not are left out, and
  an entry rule keeps only cars this game has.
- Titles and descriptions come from Spec II's `EventName`/`EventInfo`, flyers from `piece/event_flyer/` under our
  names, hall tickets (`ticket/<event>`, `ticket/ts_<event>`) renamed inside each hall's pack, and the four dealers'
  headings ("Dodge Race Events") from Spec II's EventHallRoot texts.
Tested: Four Cylinder Shootout raced at Trial Mountain with five four-cylinder rivals; Dodge's One-make Races page
with its heading, ticket and Viper-only rule; JGTC GT300/GT500 listed as championships, GT500 refusing a road car.
Cylinder rules (ours: Spec II names these events but has no rule for them in its tables, script or texts): Four
Cylinder Shootout takes L4 and Boxer4 engines, Six Cylinder Shootout L6, V6 and Boxer6, Eight-Plus V8 and up;
rotaries none. Layouts are ENGINE's second text, read from Spec II's tables. GT4's own check
(getViolatedRegulatoin) refuses the rest, so the event's garage lists only cars that fit, and the event's page has an
Engine row, red when the car you are in breaks it. Tested: the Skyline (L6) refused at Four Cylinder Shootout, the
garage offering only the Ballade; the Skyline entered and raced at Six Cylinder Shootout.
Not done: championship races not run; prize cars not checked.

**6. GT4's own events as Spec II changed them (2026-12-19).** With the image set, 208 of the disc's races take
the fields Spec II changed in their RACE rows (courses, laps, prizes, entry rules, years, rival skill; +0x10 less
ten), and 109 take Spec II's opponents where its RACES list differs (rivals in cars this game has not left out,
Spec II-only rivals and tunes copied with their keys). Licences (no `_` in the code), the free run, `sp_` and unused
rows are left alone, and so are the races Spec II dropped (FF/FR/MR/4WD Challenge and Mini rounds 4-5, the old
JGTC rows): they stay, as results in saves name them. Where Spec II dropped a race and put a later one of the event in its
row, the changes go to the disc's own race on that course, and the dropped race keeps the disc's fields with Spec II's prizes:
the Sunday Cup (High Speed Ring dropped, Clubman Stage Route 5 in its row) and ten hard rallies (run in reverse only).
Converted Spec II saves follow (`tools/specii_save_map.py`, `moved_races`). `specii_event_changes=false` in `gt4.ini`
(`GT4_SPECII_EVENT_CHANGES=0`) keeps the disc's events. Tested: FF Challenge pays 3,000 for a win (the disc: 1,500),
runs at Hong Kong, Grand Valley and Motegi, and raced at Motegi with Spec II's rivals.
Spec II's Special Car hall is empty in 1.10 (its list has only the hall's picture pack), so there is nothing to add.

**Exhaust layers (2026-12-19).** The race's second engine layer is the exhaust, one folder per muffler: `normal0`-`3`
(0 the car's own) and `turbo0`-`3` with a turbo kit (func_003923D0). Spec II's executable names only these eight; its
`exh0`-`3` files are never loaded by its own game, and are nearly all copies of one another (1,073 of 1,105) and of
`normal0`. All eight muffler layers are now served for each Spec II sound, so an upgraded muffler or kit plays Spec II's
exhaust, never the disc's under Spec II's engine (87 sound numbers are shared with retail). Where Spec II has no layer
for a muffler, the nearest it has is served, in the race's own fallback order; sounds with none (136 of the 233 Spec II
uses) get the unused `exh` copy, as retail's race needs a second layer. Test switch: `GT4_EXHAUST_TYPE=0..7`.

**Turbo kits, AWD conversions, superchargers (2026-12-19).** With the image set, Spec II's TURBINEKIT, DRIVETRAIN and
SUPERCHARGER rows for the disc's own cars that the disc has not are taken whole: turbo kits (stages 1-4) for the Golf
R32, TT 3.2 and A3 3.2, AWD conversions for 16 cars (Focus RS, Golf GTIs, Eclipses, S60 T5, ...; the Nismo GT-R LM too),
and the Crossfire's supercharger. Ours of the same name give way, and each keeps the key ours would have had, so a car
already fitted with ours is fitted with Spec II's. The shops list them through gt4_vspec_part; "@awd" names Spec II's
split. Tested: the Focus RS's tune shop sells Spec II's AWD Conversion for Cr. 10,500, "10 to 50 percent, 30 to start".
Spec II also changes byte 2 (and sometimes 0) of 333 stock DRIVETRAIN rows: drivetrain physics, not taken here.
