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

## Status

Work in progress. The game boots to its menus, races run and the cars drive, with sound and music. Licence
tests, arcade races, replays and the results screens work; the parts of the game that haven't been played
through yet will have bugs. See [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/PROGRESS.md](docs/PROGRESS.md).

What the port adds over the PS2:

- Any resolution and aspect ratio, ultrawide included, and an internal resolution up to 4x the PS2's.
- Clarity mode (full-resolution effects, filtered scaling) and an optional deflicker filter.
- High frame rate races: the world drawn between the game's 60 steps a second.
- Mouse support in the menus, XInput controllers and keyboard.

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
  display mode, image quality, the disc image, and updates from this repository's releases.

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) has the full design.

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
[gt4.ini.example](gt4.ini.example)). Saves go to `memcard\port0` beside it, in the PS2's own format.
Alt+Enter toggles borderless fullscreen.

## Licence

The port's own code: no licence chosen yet, all rights reserved. Sources from gt4-decomp keep their MIT licence;
ReGPU's files are MIT ([third_party/regpu/LICENSE](third_party/regpu/LICENSE)); zlib under the zlib licence.
Gran Turismo is a trademark of Sony Interactive Entertainment.
