# Mods

A mod here does one or more of these:

- It **replaces** Gran Turismo 4's own files: a car's model, a course, a sound, a menu's text.
- It **adds** cars, makers and rims, in the form that GT3 Revisited and GT4 Revisited use. Mods made for those work
  here as they are: see [New cars](#new-cars-makers-and-rims).
- It **adds** tracks, in GT4 Revisited's form: see [New tracks](#new-tracks).
- It **changes numbers** of the game's cars and events, or adds events, with switches and options of its own for the
  player: see [Switches and options](#switches-and-options).

The port reads mods from a folder named `mods` beside `gt4pc.exe`. Your disc image is never changed, so taking a mod
out brings the game's own files back.

- Mods work in Gran Turismo 4 (SCUS-97328), from an `.iso` or a `.chd` image. They don't work in Spec II.
- They are read when the game starts. Changes need a restart.
- A file can be any size. It doesn't have to match the one it replaces.

## Installing a mod

In the launcher, open **Mods**, then the group Mods. The disc image must have been picked (**Options**, Disc): the launcher uses
its list of files to know where a mod's files go.

| You have | Use |
| --- | --- |
| A `.zip` | **Add zip or files…**, as it is. Pick several zips to install several mods. |
| Loose files | **Add zip or files…**, and pick all of the mod's files together. They become one mod, and you name it. |
| A folder | **Add a folder…**, and pick the mod's own folder. |
| A `.7z` or `.rar` | Unpack it, then **Add a folder…**. |

The launcher finds each file's place from its folders, or from its name when it has none. GT4 uses some names many
times over (there are dozens of `rtext.rt2`), so it asks you when it can't tell. Files that aren't GT4's are left out,
and it says which.

A zip can hold several mods, such as a car and its rims, each in a folder of its own. They are installed as separate
mods.

Adding a mod whose name is already installed offers to replace the old one. That's how to update a mod.

In the list you can:

- **Switch a mod off** and on again. Its files are kept, in a folder named `mods_off`.
- Set its **Options**, if it has some. What you choose is kept when the mod is updated.
- **Remove** it, which deletes its files.
- See when two mods change the same file, and which one is used.

Close the game before adding, switching or removing mods.

### By hand

Give each mod its own folder in `mods`, with its files in the folders they have in GT4's archive:

```
gt4pc.exe
mods\
  Loud Jukebox\
    mod.ini
    projects\slide\US\rtext.rt2
  R34 engine\
    sound\...
```

Files can also go straight in `mods` without a mod's folder (`mods\projects\slide\US\rtext.rt2`), as in earlier test
builds. The launcher counts those but doesn't manage them.

### When two mods change the same file

One of them is used: the mod with the higher `priority` in its `mod.ini`, and between equals the one whose folder comes
later in the alphabet. Files straight in `mods` come before any mod's. To choose, switch the other mod off. (Renaming the folders works too, but a new version of a renamed mod installs beside
it instead of replacing it.)

### If a mod doesn't work

Open `gt4.log` beside `gt4pc.exe` and look for the lines that start with `mods:`. There is one for each file used, and
one for each file left out with the reason.

| The log says | Meaning |
| --- | --- |
| `<file> from <mod> (… bytes …)` | The file is in use. |
| `<file> is not a file in GT4.VOL: left out` | No file has that path on your disc. Check its name and folders. |
| `new car: …`, `new maker: …`, `new rim: …` | The mod's car, maker or rim is in the game. |
| `<mod>: on: …; off: …` | What the mod's switches and options are at. |
| `patches: <mod>/<file>: … changes`, `events: <mod>/<file>: …` | What a mod's own patches and events did, or why one was left out. |
| `car … is left out: …` | Its `.ini` can't be used, and why. |
| `car …: its mod isn't there …: a stand-in …` | You had this car's mod before. See [New cars](#new-cars-makers-and-rims). |
| `car …: its own model can't be used: …` | The car is there, with the body of the disc's car it is based on. |
| `<file> is left out: <other> is used for the same file` | Another mod changes it too. |
| `<file> is left out: it is not an engine sound the game can play` | It is damaged, or too big. A car that wants it keeps its donor's sound. |

If the game crashes or a car or menu looks broken, switch your mods off and turn them on one at a time. The game
trusts the files it's given: a damaged one, or one made for another version of GT4, can crash it.

## New cars, makers and rims

These mods add to the game and replace nothing. Each car is a new one, with its own name, colours, price and
performance, beside all of the disc's. This is the folder form of GT3 Revisited and GT4 Revisited:

```
My Car/
  mod.ini
  cars/my_car.ini          one file per car
  makers/my_maker.ini      a maker the game doesn't have
  wheels/my_rim.ini        a rim
  models/my_car.glb
  images/my_car.png
```

In the game, a new car is sold at its maker's dealership in GT Mode and is on that maker's page in Arcade Mode. It can
be bought, painted, tuned, saved and raced like any other. A new maker gets its own dealership on its country's page.

**If you take a car's mod out** while the car is in your garage, your save still works. The car keeps its name and
figures, and has the looks of the disc's car it is based on until the mod is back. You can also sell it. What the game
needs for this is in the folder `mods_known` beside `gt4pc.exe`: keep that folder, and take it along if you move your
save to another computer. Without it, or in an earlier version of the port, a save with such a car crashes the game.

The first start with a new mod takes longer (with a pack of 13 detailed cars about 20 seconds), while its models are made
into GT4's form. They are kept in a folder named `mod_cache` beside `gt4pc.exe`, which can be deleted at any time.

### What is used

A car is based on one of the disc's, its `donor`, and takes from it whatever its own file doesn't say. With Rygar Edition's
real gearboxes on it also has the donor's kind: H-pattern, sequential, paddles or automatic ([GEARBOX.md](GEARBOX.md)).

| File | What is read |
| --- | --- |
| `cars/*.ini` | `[car]`, `[body]`, `[powertrain]`, `[drivetrain]`, `[tires]`, `[model]` (a `.glb` and the rim), `[lamps]`, `[paints]` and `[dealer]` (price tag, picture, logo) |
| `makers/*.ini` | `[maker]`: name, country, description, icon and logo |
| `wheels/*.ini` | `[wheel]`: label, brand, model, picture, whether it is for sale; `[shape]` for a rim with a model of its own |
| `mod.ini` | `priority`, and `discs`: a mod for other discs than SCUS-97328 is left out |
| `files/…` | Replacements for the disc's own files, in GT4's folders, and engine sounds of the mod's own (below) |

**`[raw.…]` sections** in a car's `.ini` write numbers straight into the car's row of one of the game's tables, by their
place in it: `[raw.LSD]`, `[raw.SUSPENSION]`, `[raw.RACINGMODIFY]` and others, with lines such as `0x08 = 7`. A part that is sold in
stages has a row for each: plain `[raw.<table>]` is the car's as it is sold, `[raw.<table>.0]`, `.1` and so on one of them in turn, `[raw.<table>.all]` every one. A row the donor doesn't have is
passed over, and the log says so.

**An engine sound of its own** is a number no engine of the disc has: `sound_id` in `[powertrain]`, with `files/sound/engine/<number>`
and the exhaust's four, `files/sound/normal0/<number>` to `normal3` (or `turbo0` to `turbo3`). They can have more and longer
recordings than the disc's: a table of up to 4 KB and 512 KB of recordings in each file. One that is damaged or bigger is left
out, and the car keeps its donor's sound.

With a car mod installed, the game gets more memory than a PS2 has, so cars keep much more of their models: up to 60,000
triangles close by, if the car's file stays under 3 MB in a race and 5 MB in the menus. Bigger models are simplified until they
fit. What nobody sees goes first (an engine under its bonnet, the mechanics inside), what is behind the glass is next, and the
body with its livery is kept the longest. With more than 46 cars in a race, or a track mod installed, a race's files are
under 2 MB. Of cars with files that big, about 65 fit in a race: with a bigger grid chosen, that is how many race. Textures
are reduced to 256 pixels a side in a race and 512 in the menus for the game's own memory, but drawn from the `.glb`'s full pictures
(up to 2048 pixels a side) while `texture_packs` is on, as it is by default. A picture whose transparency varies stays reduced.

Paints with "metallic", "silver", "pearl" or "mica" in their name are lit as GT4 lights its own metallic paints. A
`[material.<name>]` section with `diffuse`, `specular` or `shininess` overrides that.

### A car of your own, without a disc car's shape

A `.glb` can be a whole new body. A few things to know:

- The game puts the middle between the two axles on the model's origin. Build the car around that point, or its wheels
  sit off-centre in their arches. In the file the front is at +z, the car's left at +x, and
  the road at y = 0. The game subtracts `ride_height_mm` or, if omitted, the stock front suspension height.
- A rim's model looks along +x from the plane x = 0, and is 1 unit in radius.
- Words in a material's name decide how it behaves: `paint` or `body` takes the chosen colour, `glass` or `window` is
  see-through, and `chrome` or `metal` shines. `head`, `lamp` or `light`, `tail` and `brake` are lamps, which light up.
  `brakeonly`, `headonly` and `tailonly` are the light alone: nothing is there while it is off, so give them the picture
  of the lit lamp and put them just before the lamp itself. On a model with `headonly` or
  `tailonly` nothing else lights up, and the `tailonly` light comes on for the brakes too. For a material that should not reflect
  at all, add `reflection = 0` under `[material.<name>]`.
- These keys in `[body]` say where the driver goes, in metres (x to the left, y up from the road, z forward from
  the middle between the axles):

| Key | What it is |
| --- | --- |
| `seat = x, y, z` | The driver's hip, from the road up. GT4's own cars have it about 0.41 below and 0.44 behind the steering wheel's middle |
| `steering_wheel = x, y, z` | The middle of the steering wheel |
| `steering_wheel_mm` | The steering wheel's diameter |

Without them the car keeps its donor's. A new maker can also have pictures of its own on its dealer's page: `banner` and
`banner2` in `[maker]`, 640 x 182 pixels each. With only `banner`, it is used for both.

#### Parts that can be exchanged, and pop-up headlights

- **Parts.** Put a part's meshes in a node (under `LOD0`, and again under `LOD1` if there is one) named `part:<place>.<option>`, for
  example `part:rear_wing.standard` and `part:rear_wing.high`. The car has each place's `standard` part. Another is chosen
  in the car's `.ini`; an option no node has leaves the place empty:

  ```ini
  [parts]
  rear_wing = high
  bed = lid
  ```
- **Pop-up headlights.** Put what moves in a node whose origin is on the hinge, shut as it is in the file. Give the `.glb` an animation
  whose name starts with `popup` and turns that node: its last key is how far the lamp opens. The game does the moving
  itself: up when the car's lights come on, down when they go off, in 0.7 seconds. A `headonly` material in that node lights and turns with
  it. Up to eight such nodes with names of their own; two lamps on one straight hinge can share a node.

### What isn't supported yet

| In the mod | What happens |
| --- | --- |
| `events/` (races) without `format = 2` | Left out, and the launcher says so. See [Switches and options](#switches-and-options). |
| `liveries/` (paint and stickers for other cars) | Left out, and the launcher says so. |
| `[car] records` (a car exported with its own records) | The car is left out. |
| `replacements/` (a PCSX2 texture pack) | Left out. Put that folder in `textures` instead (**Options**, Graphics in the launcher). |
| `textures/` | Left out. |
| `[shape]` on one of the disc's rims | The rim keeps its own shape. |
| A rim whose brand has no page in the rim shop | It is sold on another brand's page. |

## Making a mod

### Getting the game's files

GT4's cars, courses, menus and sounds are in one archive on the disc, `GT4.VOL`. `gt4pc.exe` can list what's in it and copy files
out. From a command prompt in its folder:

```
gt4pc.exe --list-files "C:\path\to\your disc.iso" "C:\work\files.txt"
gt4pc.exe --get-files "C:\path\to\your disc.iso" projects/slide/US "C:\work\files"
```

The first writes every path (about 18,000) to a text file. The second copies out one file, or a whole folder, to
`C:\work\files\projects\slide\US\…`. Use full paths for the output. Both run without a window and write what they did
to `gt4.log`. The command prompt doesn't wait for them to finish: put `start /wait ""` in front in a script, or if you want
the exit code.

### Changing them

- **Unpacked files.** The disc keeps most files compressed. `--get-files` unpacks them, and a mod should hold them
  unpacked: the port compresses those that need it when the game starts.
- **The same format.** A file that replaces one of the disc's isn't converted. A `.png` can't stand in for a GT4
  picture file: what you put in must be the kind of file GT4 expects there. (The models and pictures of
  [new cars](#new-cars-makers-and-rims) are converted.)
- **Only files the disc has.** A file with a path the disc doesn't have is left out.
- **Only in `GT4.VOL`.** The movies and the game's own program aren't in that list of files, so they can't be
  replaced.

To try your work, put it in a folder of its own in `mods` and start the game.

## New tracks

A track mod for GT4 Revisited adds a track beside the disc's own, and replaces nothing:

```
My Track/
  mod.ini
  courses/my_track.ini            one file per track; its name is the track's label
  models/my_track.course          the track
  models/my_track.course.ad       its computer drivers' lines
```

In the game it is the last track on its page in Arcade Mode, and always open.

```ini
[course]
name = My Track
base = autumn                     ; the disc's track it starts from
surface = tarmac                  ; or dirt, or snow
cars = 6                          ; the most in a race, up to 6

[parts]                           ; what it has of its own, from a file of the mod or another of the disc's tracks
road = models/my_track.course
scenery = models/my_track.course

[conditions]
road = dry                        ; or wet

[menu]
category = original               ; or world, city or dirt: the page it is on
description = A line about it
photo = images/my_track.png       ; also map, logo and thumb
film = movies/my_track.mpg        ; what plays behind it on Arcade Mode's page of tracks
```

- The parts are `scenery`, `reflection_scenery`, `road_reflection`, `after_cars`, `sky`, `backdrop`, `smoke`, `road`, `billboards`, `environment`, `ambience`, `effects`. What isn't named comes from `base`.
- `photo` is put on the road sign the disc's tracks have, with `logo` on it. (A photo with see-through parts is used as a whole sign, 456 x 235.) About 1280 x 420 is a good size, with nothing important in the right half.
- `logo` can be up to 176 x 96 in the menus, with a transparent background. It is also the replay's title, there 152 x 49. `thumb` is 88 x 44 and `map` 184 x 180.
- Without `photo`, `logo` and `map`, the port writes the track's name out and draws its outline.
- `film` is an MPEG-2 program stream, 640 x 448 at 29.97 frames a second, without sound, up to 256 MB; it repeats. Each frame holds two pictures of
  640 x 224, one above the other, that are shown one after the other: 59.94 a second. Without a film the page has a plain background. To make one from a video of 59.94 frames a second:

  `ffmpeg -i lap.mp4 -an -vf "scale=640:448,tinterlace=mode=interleave_top,il=l=d:c=d,format=yuv420p" -r 30000/1001 -c:v mpeg2video -b:v 8M -maxrate 9M -bufsize 1835k -g 18 -bf 2 -f vob my_track.mpg`
- The first start with a new track takes a few seconds longer, and the made track in `mod_cache` can be over 100 MB.
- A track with a sharp turn in the last 400 m before the line starts its races and time trials from the grid: a rolling start would hit the wall there.
- With a track mod installed the game gets 192 MB of memory.
- **Not supported yet:** tracks made from a `.glb`, a `[weather]` section, and track mods on a Mac.

## Switches and options

A mod can change the numbers of the game's cars and events, and add events, without a single file of GT4's in it. Each
such part has a switch in the launcher, and can have options: the player opens them with **Options** on the mod's row.
There is nothing to program: a part is a text file in the format of the port's own data patches or events (README.md,
"Data patches" and "Your own events").

`sample-mod/Longer Sundays`, in the same folder as this page, is a whole one. It makes the Sunday Cup's races longer,
pays more for them as the player likes, and adds two events:

```
Longer Sundays/
  mod.ini
  laps.ini
  events/sunday_sprint.ini
  events/sunday_finale.ini
  readme.txt
```

Its `mod.ini`:

```ini
name = Longer Sundays
author = Rygar Nelson
version = 1.0
format = 2

[feature:laps]
name = Longer races
about = Every Sunday Cup race runs twice its laps
default = on
patches = laps.ini

[option:bonus]
name = Prize money
about = What the longer races pay, compared with GT4
feature = laps
choices = 100%, 150%, 200%
default = 150%

[feature:events]
name = Two new races
events = events

[conflicts]
mods = Shorter Sundays
```

and its `laps.ini`, where `{bonus}` is what the player picked:

```ini
[event:am_sunday]
laps = x2
prizes = {bonus}
```

| Line | What it does |
| --- | --- |
| `format = 2` | Needed for everything below. A mod without it works as it always did. |
| `[feature:key]` | A switch. The key is yours: letters, digits, `-` and `_`. Don't change it later: the player's choice is kept under it. |
| `name`, `about` | What the launcher shows. |
| `default` | `on` or `off`: how it is until the player says otherwise. Without this line it is on. |
| `patches` | A file in the format of `patch.ini.example`, or a folder of them. |
| `events` | A file in the format of `event.ini.example` (one event), or a folder of them. |
| `[option:key]` | A choice the player has. In the files of its `feature`, `{key}` becomes the word chosen. |
| `choices`, `default` | The words, with commas between, and the one it is at first (or else the first). |
| `[conflicts]` `mods` | The names of mods this one can't be used with. The launcher offers to switch the other one off. If both are on, the switches of one of them are left out: the one that also loses when [two mods change the same file](#when-two-mods-change-the-same-file). |

Good to know:

- Changes show at the game's next start.
- Mods' patches are used in the order of their `priority`, then of their folders' names. The player's own files, in
  `patches`, come last and have the last word. Each starts from where the last one left things.
- A number can be new (`250`), a change (`+10%`, `-50`, `x1.5`) or a part of the old one (`150%`).
- An event is known by its file's name, which its results are kept under. Give the file a name nobody else will use:
  of two events with the same one, only the first is in the game.
- For the names of cars, courses and events, put any `.ini` in the port's own `patches` and `events` folders and start
  the game once: it writes a `names.txt` into each.
- What the player chose is in `mods_options.ini` beside `gt4.ini`. Removing the mod forgets it; updating it doesn't.
- If part of a file can't be used, the rest is. The mod's options page says so, and the log has every line.
- A mod can have all of it together: switches, new cars, and files in place of GT4's.

Menus, the game's program and its shaders can't be changed by a mod.

## Packaging a mod

Pack a `.zip` whose folders match GT4's, starting from the top folder in the archive (`projects`, `car`, `sound`, …):

```
Loud Jukebox.zip
  mod.ini
  readme.txt
  projects/slide/US/rtext.rt2
```

1. **Keep the full folders.** They are what tells the launcher where each file goes, so nobody is asked anything.
   Capital letters don't matter.
2. **One folder around it all is fine** (`Loud Jukebox/projects/…`). The launcher looks past it.
3. **One version per zip.** If there's a red and a blue version, make two zips. A zip with two files for the same
   place is refused.
4. **Put in only the files you changed.** Every extra file is one more that can clash with another mod.
5. **Use `.zip`**, not `.7z` or `.rar`, and don't put a zip inside the zip.
6. **Add a `mod.ini`** so that the launcher can show what it is.

### mod.ini

A plain text file at the top of the zip. Every line is optional:

```ini
name = Loud Jukebox
author = Your name
version = 1.0
description = Puts the Jukebox's button names in capitals.
priority = 10
```

`format = 2` and the sections for [switches and options](#switches-and-options) go in it too.

`name` is what the mod is called in the launcher, and its folder in `mods`. Keep it the same from one version to the
next, so a new version replaces the old. Without it, the zip's file name is used. Keep the description to a sentence
or two. `priority` only matters when two mods change the same file: the higher one is used. A `[mod]` line above them all,
as GT4 Revisited's mods have, is fine.

A `.txt` or `.md` read-me is kept with the mod. Pictures and other files that aren't GT4's are left out.

### What doesn't go in a mod

| This | Goes here instead |
| --- | --- |
| Texture packs made for PCSX2 (`.png`, `.dds`) | The `textures` folder: **Options**, Graphics in the launcher |
| Songs for the Jukebox (`.mp3`) | The `mp3` folder: **Enhancements**, **Sound** |
| MIDI songs for the World Map (`.mid`) | The `midi` folder: **Enhancements**, **Sound** |
| Race cameras | `cameras.ini` beside `gt4pc.exe` (see `cameras.ini.example`) |
| PCSX2 cheats and patches (`.pnach`) | Not supported: they change the PS2 program, which this port doesn't run |
| Disc patches (`.xdelta`) and whole disc images | Not supported: share the changed files instead |

A picture in the `textures` folder can be for one car alone, used while you drive it: put `@` and the car's name, as GT4
shows it, behind PCSX2's name (`e7963e2270e870f6-c7571f79372c062b-000019d4@Honda S2000 Type V '03.png`). Only its letters
and figures count. Cars of one family share textures, and one with its wheel on the other side shows them mirrored.

### Before you share it

- Install your own zip with the launcher and check that the `mods:` lines in the log list every file.
- Say in the read-me what it changes.
- Share only what you made or have permission to share. A mod shouldn't be a way to hand out GT4's own files.

## For AI agents and scripts

The launcher does everything its Mods page does from the command line too, without opening a window or asking anything.
To have an AI assistant make or install a mod, point it at this file: a copy is in the game's folder, beside
`gt4pc.exe`.

```
launcher\GT4Launcher.exe mods <command> …
```

| Command | What it does |
| --- | --- |
| `mods list` | The mods installed, the folders they are in, the game's folder and the disc image. Start here. |
| `mods files [text]` | The disc's files whose path has this text in it. |
| `mods get <path in GT4.VOL> <folder>` | Copies a file, or a folder of files, off the disc, unpacked. |
| `mods check <zip, folder or files>` | Where each file would go, what would be left out, and warnings. Changes nothing. |
| `mods install <zip, folder or files>` | Installs it. `--replace` allows it to take the place of a mod of the same name. |
| `mods on <mod>`, `mods off <mod>`, `mods remove <mod>` | By the `name` that `mods list` gives. `remove` deletes the mod's files. |
| `mods switches <mod> [<key>=<value> …]` | Its own [switches and options](#switches-and-options), and setting them: `laps=off`, `bonus=200%`. `--defaults` puts them back first. |
| `mods log` | The lines about mods from the game's last run. |

More options: `--name <name>` names a mod made of loose files. `--place <file>=<path in GT4.VOL>` says where a file
goes when GT4 uses its name more than once, and can be given several times. `--out <file>` also writes the answer to
a file.

The answer is one JSON object on standard output, with `ok` true or false and an `error` in plain words.

| Exit code | Meaning |
| --- | --- |
| 0 | Done. |
| 1 | It failed. `error` says why. |
| 2 | The command was wrong. `commands` lists the right ones. |
| 3 | It needs a decision. `needs` is `place` (choose from `places`, pass `--place`), `name` (pass `--name`) or `replace` (pass `--replace`). |

The launcher is a window program, so PowerShell only waits for it and shows its answer when the output is piped:

```powershell
& .\launcher\GT4Launcher.exe mods list | Out-String
```

### A whole mod, step by step

This one changes the Jukebox's "Play song" hint to capitals. Run it in the game's folder, and use a work folder
outside `mods`.

```powershell
$mods = ".\launcher\GT4Launcher.exe"
& $mods mods files slide/US | Out-String
& $mods mods get projects/slide/US/rtext.rt2 C:\work\disc | Out-String

# Edit a copy: C:\work\Loud Jukebox\projects\slide\US\rtext.rt2, "Play song" -> "PLAY SONG" (same length, bytes).
# Add C:\work\Loud Jukebox\mod.ini with a name, author and version.

& $mods mods check "C:\work\Loud Jukebox" | Out-String
& $mods mods install "C:\work\Loud Jukebox" | Out-String
```

To share it, zip what is inside `Loud Jukebox` and run `mods check` on the zip.

### Testing without a window

`gt4pc.exe` can run hidden and silent, take pictures and stop by itself. Set these environment variables, then run
`gt4pc.exe --boot "<disc image>"` from an empty folder:

| Variable | Use |
| --- | --- |
| `GT4_HIDDEN=1` | No window, no sound. |
| `GT4_RUN_SECONDS=58` | Stop after that many seconds. |
| `GT4_SHOT=20,40,57` | At those seconds, save the picture as `frame_20.png` and so on, in the current folder. |
| `GT4_INPUT=29:up,32:right,35:cross*0.5` | Press buttons: `<second>:<button>`, and `*<seconds>` to hold one. Buttons: `up down left right cross circle square triangle l1 r1 l2 r2 l3 r3 start select`. |
| `GT4_MEMCARD=C:\work\card` | Another memory card folder. **Always set it**, to an empty folder or a copy, so the test can't change the player's save. |
| `GT4_LOG_DIR=C:\work\run` | Where `gt4.log` goes (the folder must exist). |
| `GT4_MODS_OPTIONS=C:\work\options.ini` | Another `mods_options.ini`, for what is chosen of the mods' switches. |
| `GT4_PATCHES_LOG=1` | Every byte that patches changed, in the log. |
| `GT4_MODS_DIR=C:\work\mods` | Another mods folder, to try a mod without installing it. It holds a folder per mod, as `mods` does. |

An exit code of 0 means the run ended normally. Then look at the `mods:` lines in `gt4.log` and at the pictures. A
`FATAL` line in the log is a crash.

### Rules for agents

- Run `mods check` before `mods install`, and read `left` (files left out), `warnings` and `adds` (the new cars, makers,
  rims and tracks, each with its `kind`, `label` and `name`).
- To make a new car, follow [New cars, makers and rims](#new-cars-makers-and-rims).
  `gt4pc.exe --mod-files "<disc image>" "<folder>"` converts the installed ones without starting the game, writes the
  files made to that folder, and puts what went wrong in `gt4.log`.
- Leave the `mods_known` folder alone: without it, a save that has a removed mod's car crashes the game.
- Ask the player before `--replace` or `remove`, and don't guess a `--place`: a wrong one can crash the game.
- Close nothing yourself. If the game is running, `install`, `on`, `off` and `remove` fail and say so.
- Never change the disc image, the player's `memcard` folder, or files in `mods` that belong to another mod.
- The formats of GT4's files aren't documented here. Change bytes you can account for, keep the rest as they were, and
  test the result in the game.
