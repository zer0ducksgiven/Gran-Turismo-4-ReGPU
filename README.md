# Gran Turismo 4 ReGPU

A native Windows port of **Gran Turismo 4** (NTSC-U, SCUS-97328 v1.01). It is not an emulator: the
game's own code is compiled to native x86 from the [gt4-decomp](https://github.com/gustavocanepa/gt4-decomp)
decompilation, and the PlayStation 2's hardware is replaced with native PC code, including a Direct3D 12
renderer modelled on [ReGPU](https://github.com/zer0ducksgiven/ReGPU).

Created by [zeroducksgiven](https://github.com/zer0ducksgiven), developed with Claude Code.

> **No game data is included.** You need your own Gran Turismo 4 disc, as an `.iso` image. The port reads
> everything (code tables, cars, tracks, sound, music) from it while it runs.
>
> An independent project, not affiliated with or endorsed by Sony Interactive Entertainment, Polyphony Digital
> or the gt4-decomp project.

## Screenshots

Captured from the port on 3 Dec 2026 at render scale 3 (internal 1920x1344), AI driving.

![Capri: Rings of Amalfi](docs/screenshots/capri.jpg)

| Deep Forest Raceway | Grand Canyon (dirt) |
|---|---|
| ![Deep Forest Raceway](docs/screenshots/deep-forest.jpg) | ![Grand Canyon](docs/screenshots/grand-canyon.jpg) |

## Status

Work in progress, playable. The parts of the game that haven't been played through yet will have bugs;
please report them as issues. See [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/PROGRESS.md](docs/PROGRESS.md).

What works:

- Boot, intro and attract movies, and every top-level menu.
- GT Mode: the world map, dealers and buying cars, tune shops, the garage, licences (demos play back
  bit-exact) and the Driving Park.
- Arcade: single races, Time Trial, City, Dirt & Snow courses, two-lap races to the results screen and the
  replay. Replay Theater, and saving replays from GT Mode (replays saved on PCSX2 load too).
- Photo mode: taking and developing photos.
- Sound: a native SPU2 mixed through WASAPI, with the SPU's reverb on libsd's presets: menu effects and music,
  race engines, tyres and race music.
- Saves in the PS2's own memory card format.

What the port adds over the PS2:

- Any resolution and aspect ratio, and an internal resolution up to 4x the PS2's. On ultrawide screens (21:9, 32:9) races fill the screen with a wider view, drawn as sharp as at 16:9, while the HUD, mirror and race menus stay in the middle at 16:9 (turn on GT4's own widescreen option for the 16:9 HUD). Menus and movies are 16:9 with bars.
- Clarity mode (full-resolution effects, filtered scaling) and an optional deflicker filter.
- Sharp UI (launcher Enhancements tab, `ui_upscale = off | 1080p | 1440p` in `gt4.ini`): the menus',
  fonts' and race HUD's 2D art is redrawn 3x (1080p) or 4x (1440p) on the GPU the first time it is drawn,
  from the textures the game reads off your own disc. Nothing is downloaded or saved, and the layout is
  unchanged. Pair it with an internal resolution of at least the same factor (`render_scale`).
- PC font (with Sharp UI; Enhancements tab, `ui_font` in `gt4.ini`: an installed font family or a
  `.ttf`/`.otf` file): the game's text drawn from a vector font, each letter fitted to the cap height,
  baseline and ink box of the PS2's, with the closest weight of the family. GT4's lettering is close to
  ITC Avant Garde Gothic Demi: the port comes with TeX Gyre Adventor, a free font in that style
  (`assets/fonts`, GUST Font License), and uses it by default. Characters the font draws too
  differently keep the redrawn art.
- High frame rate: races run uncapped, as many pictures a second as the PC and screen allow (not tied to
  multiples of 60), each drawn at its own moment between the game's 60 steps a second; menus get
  in-between pictures too. The game itself still runs at its own speed.
- Shaders compiled and cached at first boot, so races don't hitch on new effects.
- Mouse in the menus and the race pause menu, XInput controllers as a DualShock 2 (triggers as analogue
  pressure), keyboard driving, and a right-stick look camera in races.
- Steering wheels of any make (launcher Wheel tab, `wheel` and `ffb_*` in `gt4.ini`): Logitech, Thrustmaster,
  Fanatec, Simagic, Moza, Simucube and others, through DirectInput, with force feedback. GT4 sees the wheel as
  a Logitech Driving Force Pro, the wheel it was made for (900 degrees, separate pedals), and its own force
  effects (road and tyre forces, damping, the centring spring) drive the wheel's motor. See
  [docs/WHEELS.md](docs/WHEELS.md).
- Ultracam (launcher Enhancements tab, `chase_camera` in `gt4.ini`): an extra third-person race view in the manner of Forza Motorsport's, after GT4's own
  chase view in the change-view cycle (V / Tab / the controller's View button). It sits closer
  and a little higher than GT4's chase view, aims ahead of the car, and swings out as the car turns, its heading
  lagging the car's on a damped spring (tuned after Forza Motorsport 2's follow camera). Its settings
  page opens from the race pause menu (the camera chip under it: Tab / View) and changes the view live:
  orbit point (rear, middle or front), field of view, distance, height, tilt, turn rotation, rotation smoothing, look-ahead, speed field of
  view, speed pull-back, camera shake, and a reset. They are saved in `gt4.ini` (`chase_*`, below). The
  page is drawn by the port over the game: GT4's pause menu is the game's own widget data and scripts,
  which a new page cannot be added to without new script bytecode.
- Memory cards (launcher Saves tab, `memory_card` in `gt4.ini`): any number of cards, one folder each in
  `memcard`, and the one played picked from a list. Back up, restore, duplicate, rename, delete (backed up
  first), export as a zip, export the GT4 save as a `.psu`, and copy a GT4 save from card to card. Imports
  PCSX2 memory cards (`.ps2` images and folder cards), `.psu` saves and the zips, so a save from PCSX2 or
  a real PS2 carries on here.
- 360 Hz car physics by default, with 60 Hz (the PS2's) in the launcher (see
  [docs/PHYSICS-360HZ.md](docs/PHYSICS-360HZ.md)). At 60 Hz, the older fixed high frame rate mode
  (120, 180, 240 fps...) is available as High frame rate races.
- Runs on Linux under Wine with VKD3D-Proton (tested in WSL2; `tools/wine`).

Known gaps:

- Sound levels and reverb have not been compared against PCSX2 recordings; the echo and delay reverb modes
  ignore their delay and feedback settings (GT4 has only been seen using studio C).
- Brightest highlights are a few levels darker than PCSX2; some blend modes are not yet GS-exact.
- The pre-race fly-by can drop frames on slower CPUs; movies decode slowly.
- Large parts of GT Mode (championships, endurance races) are not yet tested.
- Sharp UI is unfinished; leave it off for now.
- Menu sound sometimes wobbles, mostly in Arcade mode.
- Some very minor graphical glitches remain.
- Ultrawide is new: checked at 21:9 and 32:9 in races, replays and the race pause menu; split screen and photo mode
  stay 16:9.

## Credits

- **[gt4-decomp](https://github.com/gustavocanepa/gt4-decomp)** by Gustavo Canepa and contributors (MIT).
  This port exists because of their work: a matching decompilation of GT4's engine, 98% of its functions,
  which is the game code this port compiles. Their project in turn builds on
  [OpenAdhoc](https://github.com/Nenkai/OpenAdhoc) and the
  [Gran Turismo Modding Hub](https://nenkai.github.io/gt-modding-hub/)'s format documentation, which this
  port also uses (the GT4 volume format, for one).
- **[ReGPU](https://github.com/zer0ducksgiven/ReGPU)** (MIT): the renderer's design and code
  ([third_party/regpu](third_party/regpu)).
- [PCSX2](https://pcsx2.net/): the reference the picture and sound were checked against. No PCSX2 code is
  used.
- [zlib](https://zlib.net/) (zlib licence), [Photino.NET](https://www.tryphotino.io/) (Apache 2.0) for
  the launcher.
- [TeX Gyre Adventor](https://www.gust.org.pl/projects/e-foundry/tex-gyre) by the GUST e-foundry (GUST Font
  License) for the PC font option.

## How it works

- **Game code:** gt4-decomp's C and C++ (`src/game`, imported at the revision in
  [src/game/decomp.lock](src/game/decomp.lock)), compiled with clang-cl for 32-bit Windows. Where the PS2
  and the PC disagree (calling conventions, float maths, 64-bit values) the fix is a per-function override in
  `src/game/override`; checkers in `tools/check_*.py` find each class of mismatch.
- **EE kernel and IOP:** threads, semaphores, interrupts and the IOP's servers (disc, memory card, sound,
  music streaming, pad) are native (`src/hal`).
- **Graphics:** the Graphics Synthesizer is replaced by a Direct3D 12 renderer; the VU1 microcode the game
  uploads is translated to native code (`tools/vu1_translate.py`).
- **Sound:** the SPU2 is reimplemented natively and mixed through WASAPI.
- **Launcher:** `launcher/` is the settings and update app (C#, .NET 10, Photino/WebView2): resolution,
  display mode, image quality, the disc image, memory cards and backups, and updates from this
  repository's releases.

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) has the full design.

## Installing

Download `GT4-ReGPU-Setup-<version>.exe` from [Releases](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases)
and run it. It installs per user (no administrator rights) and asks for your disc image, which must be
exactly this one:

| | |
|---|---|
| Game | Gran Turismo 4, USA (NTSC-U), version 1.01 |
| Serial | SCUS-97328 |
| Size | 5,314,478,080 bytes |
| SHA-1 | `5b1dbf056f45f8023e8e4958e6d7deb31fc64a47` |
| MD5 | `b179e241b9e696063a8c915f1bde78e1` |
| CRC32 | `d1d25931` |

The installer reads the whole image to check it (about a minute). Other versions and regions don't work:
the port is compiled from this disc's code. Your image stays where it is; the port reads it while it runs.

Needs 64-bit Windows 10 or 11 and a Direct3D 12 GPU. The launcher uses Microsoft Edge WebView2, which the
installer downloads if it is missing.

Updates: the launcher's Updates tab checks this repository's releases and installs the newest
`GT4-<version>-patch.zip` over your install. Your saves (`memcard`) and settings (`gt4.ini`) are kept, and
uninstalling leaves them too. Problems: the launcher's Report tab sends a bug report with your `gt4.log`
(your Windows user and PC names are removed first).

Releases are built with `installer\build-release.ps1` (Inno Setup 6): it stages the port's own files only.

## Building

Needs Visual Studio 2022 Build Tools (C++ workload with the C++ Clang tools), CMake 3.25+, Ninja and
Python 3. The launcher needs the .NET 10 SDK.

1. Get the decomp at the pinned revision (see [docs/GAME-BUILD.md](docs/GAME-BUILD.md)):
   ```bat
   git clone https://github.com/gustavocanepa/gt4-decomp third_party\gt4-decomp
   git -C third_party\gt4-decomp checkout <commit in src\game\decomp.lock>
   ```
2. Build the game library and the executable:
   ```bat
   build.cmd Release
   ```
   GAME-BUILD.md covers the game library steps (`tools/port_import.py`, `port_build.py`, `port_link.py`).
3. Build the launcher:
   ```bat
   dotnet build -c Release launcher\GT4Launcher
   ```

## Running

Start the launcher, pick your disc image on the Play page and press Play. Or run the game directly:

```bat
build\Release\gt4pc.exe --boot "path\to\SCUS-97328 (1.01).iso"
```

Settings live in `gt4.ini` beside `gt4pc.exe` (the launcher edits it; see
[gt4.ini.example](gt4.ini.example)). Saves go to `memcard\port0` beside it (or the card picked on the launcher's Saves tab), in the PS2's
own format.
Alt+Enter toggles borderless fullscreen.

The chase camera's keys (its pause-menu page writes them; values outside the ranges are clamped):

| Key | Default | Range | |
|---|---|---|---|
| `chase_camera` | `true` | | offered by change view (after GT4's chase view) |
| `chase_orbit` | `rear` | `rear`, `middle`, `front` | the point the camera swings round: the car's middle, or about its rear or front axle |
| `chase_fov` | 54 | 35 to 95 | vertical field of view, degrees (GT4's chase view: 48) |
| `chase_distance` | 3.3 | 3 to 14 | metres behind the car (GT4's chase view: about 5.9) |
| `chase_height` | 1.9 | 0.5 to 6 | metres above it (GT4's chase view: about 1.6) |
| `chase_tilt` | -6 | -10 to 25 | degrees further down than looking at the car |
| `chase_swing` | 75 | 0 to 100 | % of the heading lag shown: how far the camera swings out in turns |
| `chase_smoothing` | 10 | 0 to 100 | % how slowly the heading follows the car's (0 stiff, 100 loose) |
| `chase_look_ahead` | 3.25 | 0 to 10 | metres ahead of the orbit point the camera aims |
| `chase_speed_fov` | 12 | 0 to 25 | degrees wider at 250 km/h |
| `chase_speed_distance` | 0.9 | -2 to 4 | metres further back at 250 km/h |
| `chase_shake` | 65 | 0 to 100 | % high-speed shake |

The steering wheel's keys (the launcher's Wheel tab writes them):

| Key | Default | Range | |
|---|---|---|---|
| `wheel` | `auto` | `auto`, `off`, part of a name | the wheel: auto is the first steering wheel Windows lists |
| `wheel_rotation` | 900 | 90 to 2520 | the rotation the wheel's own driver is set to, degrees (GT4 steers as a 900 degree wheel) |
| `wheel_deadzone` | 0 | 0 to 20 | % of the steering travel around the centre |
| `wheel_steer` | `x` | an axis | the steering axis; `-x` turns it round |
| `wheel_throttle`, `wheel_brake`, `wheel_clutch` | `y`, `rz`, `s0` | an axis | the pedals: `x y z rx ry rz s0 s1`, with `+` or `-` in front for the way pressed (none: away from where the pedal rests at the start) |
| `ffb_gain` | 50 | 0 to 100 | % overall force feedback strength |
| `ffb_constant`, `ffb_damper`, `ffb_spring` | 100 | 0 to 200 | % of GT4's road and tyre forces, its damping and its centring spring |
| `ffb_invert` | false | true, false | the road and tyre forces push the other way (for a wheel that pulls the wrong way) |

### Controls

| | Keyboard and mouse | Controller |
|---|---|---|
| Menus | Arrows / WASD move, Enter or Space Cross, X Circle, Esc or Backspace Triangle, F Square, Q/E L1/R1, Tab Select, P Start; the mouse points and clicks (a first click switches to it from the keyboard or controller), the wheel scrolls lists | D-pad and buttons |
| Driving | W / Up accelerate, S / Down brake, A / D or Left / Right steer, Space handbrake, E or Shift shift up, Q or Ctrl shift down, R reverse, C look back, V or Tab change view | Triggers (analogue), left stick |
| Look around | | Right stick |
| Pause | Esc, P or Pause; then the mouse picks an option | Start |
| Chase camera page | In the pause menu: Tab opens it; Up/Down choose, Left/Right change, F resets a row, Esc or X goes back | View opens it; d-pad or left stick, X (Square) resets a row, B or Y goes back |

Any XInput controller works as a DualShock 2. A steering wheel drives as a Driving Force Pro: plug it in
before starting the game, and set it up on the launcher's Wheel tab. F9 saves the last pictures shown (a capture aid).

### Linux

`tools/wine/setup.sh` prepares a Wine prefix with VKD3D-Proton; `tools/wine/run.sh` runs a build in it.
Any Wine with VKD3D-Proton and a Vulkan 1.3 driver should work the same way.

## Licence

The port's own code: no licence chosen yet, all rights reserved. Sources from gt4-decomp keep their MIT licence;
ReGPU's files are MIT ([third_party/regpu/LICENSE](third_party/regpu/LICENSE)); zlib under the zlib licence;
TeX Gyre Adventor under the GUST Font License ([assets/fonts/GUST-FONT-LICENSE.txt](assets/fonts/GUST-FONT-LICENSE.txt)).
Gran Turismo is a trademark of Sony Interactive Entertainment.
