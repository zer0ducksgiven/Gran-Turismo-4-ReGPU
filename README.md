# GT4 PC

A native Windows port of Gran Turismo 4 (NTSC-U, SCUS-97328 v1.01), built from the
[gt4-decomp](https://github.com/gustavocanepa/gt4-decomp) sources. It uses no emulation: the game
runs as native code, with a native D3D12 renderer modelled on
[ReGPU](https://github.com/zer0ducksgiven/ReGPU), native sound, and any resolution and aspect
ratio, ultrawide included.

Independent project: not affiliated with or endorsed by gt4-decomp, GT4 Native, Sony Interactive
Entertainment or Polyphony Digital. **No game data is included; you need your own disc image.**

**Status: M0, skeleton.** It opens a D3D12 window with a calibration image, reads and verifies your
disc, and sets up the PS2 memory map. It does not run the game yet. See
[docs/ROADMAP.md](docs/ROADMAP.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Build

Visual Studio 2022 Build Tools (C++ workload; the "C++ Clang tools" component is recommended),
CMake 3.25+, Ninja.

```bat
build.cmd Release
```

## Run

```bat
build\Release\gt4pc.exe --check-disc "path\to\SCUS-97328 (1.01).iso"
build\Release\gt4pc.exe
```

Settings go in `gt4.ini` beside the executable (see `gt4.ini.example`). Alt+Enter toggles
borderless fullscreen.

## Licences

Original code here: see `LICENSE` (to be chosen). Files from ReGPU: MIT, `third_party/regpu/LICENSE`.
Sources imported from gt4-decomp keep their MIT licence. zlib: zlib licence.
