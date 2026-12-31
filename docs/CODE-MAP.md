# Code map

Where to look first. The comment at the top of each file says more; [ARCHITECTURE.md](ARCHITECTURE.md) and
[X64.md](X64.md) say why it is built this way. `tools/dev fn NAME` shows a function and where it is used, by name or by
its address on the PS2.

## From the game's code to the exe

| Where | What | How it gets into the game |
| --- | --- | --- |
| `third_party/gt4-decomp/src` | GT4's own code, decompiled. Not ours, never edited here; the commit is in `src/game/decomp.lock` | `tools/port_import.py` rewrites it into `build/game/src`, `tools/port_build.py` compiles that |
| `src/game/override/<same path>` | A file here **replaces** the decompilation's of the same path. Most changes to the game's behaviour | the same |
| `src/game/include` | Headers for the overrides and the runtime; laid over the decompilation's own | |
| `src/game/runtime/*.c` | Native versions of functions the decompilation has no C for, and the game's side of our features | `tools/port_link.py` |
| `src/game/runtime/recomp_gen*.c` | What is left: PS2 instructions as C. **Written by `tools/gen_recomp.py`**, not edited | the same |
| `src/hal`, `src/host`, `src/native` | The PS2's hardware and our features (hal), Windows and Direct3D (host), the mesh path (native) | CMake (`CMakeLists.txt`) |
| `src/specii` | Spec II in its own exe (gt4pc-specii) | `docs/SPEC-II-PLAN.md` |

A function has one winner: an override, else the decompilation's file, else a native in `src/game/runtime`, else the
recompiled copy. An override that doesn't compile falls back to that without an error: `tools/dev build` checks.

The game's code runs with 4-byte pointers inside a 64-bit program, on a calling convention of its own; read
[X64.md](X64.md) before calling between `src/game` and `src/hal`.

## The game's code by part

| Part | In `third_party/gt4-decomp/src` and `src/game/override` |
| --- | --- |
| Races, cars, physics, HUD, licences | `race` |
| Menus and widgets | `ui` |
| Adhoc, the menus' script language | `adhoc` |
| Cars, events, garage, saves | `gamedata` |
| Rendering library, models | `engine`, `runtime` |
| Movies, sound | `media` |
| Sony's libraries | `libstream` |

`tools/ee_dis.py ADDRESS` prints the original instructions, `tools/m2c.py ADDRESS` a draft in C, `tools/addr2func.py` the
function of a native address (a crash in `gt4.log`).

## By subject

| Subject | Files |
| --- | --- |
| Start, memory map | `src/main.cpp`, `src/hal/memory.cpp`, `game.cpp`, `game_host.cpp`, `low_memory.cpp` |
| Settings (`gt4.ini`) | `src/host/settings.cpp`; described in `gt4.ini.example`; in the game's Options `src/hal/regpu_menu.cpp`, `src/game/runtime/regpu_options.c` |
| Window, frames, device loss, screenshots | `src/host/presenter.cpp` |
| What the GPU still uses, followed (`GT4_GPU_LIFETIME`) | `src/host/gpu_lifetime.cpp` |
| Drawing | `src/hal/gif.cpp` → `gs.cpp` (the PS2's GS) → `src/host/gs_renderer.cpp` (Direct3D 12, the shaders too: 9,000 lines, search it). Meshes without the VU1 programs: `src/native/shape.cpp`. [NATIVE-RENDERER.md](NATIVE-RENDERER.md) |
| VU0, VU1 | `src/hal/vu0.cpp`, `vu1.cpp`, `vu1_rt.h`; the translated programs `vu1_gen.cpp`, `vu1_fast.cpp`, `vu0_gen.cpp` are written by `tools/vu1_translate.py`, `vu1_optimize.py` |
| Light, night, weather, tone | `src/host/envlight.cpp`, `castshadow.cpp` (the sun's shadows; what throws them: `src/hal/rygar/casters.h`; what stands before the sun, for the disc, the rays and the cars, and what is a tunnel: `sunlight.h`), `src/hal/rygar/day_paint.h` (a course painted as a night, by day), `src/hal/rygar/lamp_heads.h` (where the lamps beside a course are, and their glass), `lamp_models.h` (the ones that are flat on the disc get a body), `car_lamps.h` (which shapes of a car are its lit lamps), `renderer/car_normals.inl` (which way the cars' surfaces face, for the lamps' and the moon's light), `sslight.cpp`, `tonemap.cpp` |
| Sound | `src/hal/spu2.cpp`, `iop_sound.cpp`, `iop_bgm.cpp`, `src/host/audio.cpp` |
| Pads, wheels, keyboard | `src/hal/iop_pad.cpp`, `src/host/ps_pad.cpp`, `wheel.cpp` ([WHEELS.md](WHEELS.md)); no press is lost between two frames: `src/host/pad_latch.h` |
| Cameras | `src/hal/chase_camera.cpp`, `look_camera.cpp` |
| Race HUD | `src/hal/hud_art.cpp`, `dial_art.cpp`, `src/game/runtime/dial_hud.c` |
| Wide and triple screens | `src/hal/ultrawide.cpp`, `triple.cpp` |
| Memory card | `src/hal/iop_mc.cpp` |
| Disc, GT4.VOL | `src/disc`, `src/hal/disc_volume.cpp` |
| Changes to menu scripts | `src/hal/script_patch.cpp`, `menu_scripts.cpp` (every mod's), `pause_menu.cpp` |
| Installed mods | `src/hal/mod_events.cpp`, `mod_cars.cpp`, `mod_mesh.cpp`, `mod_simplify.cpp`, `engine_bank.h`, `data_mods.cpp`, `data_patches.cpp`, `paints.cpp`, `texpack.cpp` ([MODS.md](MODS.md)) |
| Z-tune ("vspec" in the source) | `src/hal/vspec*.cpp`, `backfire.cpp`, `used_lots.cpp`, `src/game/runtime/vspec_car.c` ([VSPEC-PLAN.md](VSPEC-PLAN.md)) |
| Rygar Edition | `src/hal/rygar` (the host's side), `src/game/runtime/rygar_*.c` (the race's), `src/game/include/rygar*.h` between them ([RYGAR-EDITION-PLAN.md](RYGAR-EDITION-PLAN.md)) |
| Its real gearboxes: clutch, H-shifter, stalling | `src/game/include/gearbox.h`, `src/game/runtime/gearbox.c`, `src/hal/rygar/gearbox*` ([GEARBOX.md](GEARBOX.md)) |
| The computer's drivers | `src/game/include/ai_driver.h`, `src/game/runtime/ai_driver.c`, `src/hal/ai_road.cpp` ([AI-DRIVERS.md](AI-DRIVERS.md)) |
| Which built-in mod is on, their switches | `src/hal/modules.cpp` |
| Car damage | `src/game/runtime/damage.c`, `damage_model.c`; scratches: `src/host/scratches.cpp`, `Scratches` in `src/host/renderer/gs.hlsl` |
| Grids of more than six | `src/game/runtime/grid_ext.c`, `grid_list.c`, `results_list.c` |
| Automation of a running game | `src/host/automation.cpp`, `src/game/runtime/auto_race.c`, `tools/gt4_auto.py` ([AUTOMATED-TESTING.md](AUTOMATED-TESTING.md)) |
| Launcher | `launcher/GT4Launcher`: C# (`Bridge.cs` answers the pages) and the pages in `wwwroot` |
| Releases | `installer`, `tools/make_linux.py` |

## Written by a tool

`.ignore` keeps these out of ripgrep's and most editors' searches; `rg -u` and `git grep` look in them.

| File | Written by |
| --- | --- |
| `src/game/runtime/recomp_gen*.c` | `tools/gen_recomp.py` |
| `src/hal/vu1_gen.cpp`, `vu0_gen.cpp`, `vu1_fast.cpp` | `tools/vu1_translate.py`, `tools/vu1_optimize.py` |
| `src/hal/parts_sheet.h`, `ztune_logo.h`, `map_models.h` | `tools/parts_sheet.py`, `ztune_logo_h.py`, `map_models.py` |
| `src/hal/rygar/icons.h`, `light_data.h`, `circuit_gates.h` | `tools/rygar_icons.py`, `rygar_data.py`, `rygar_gates.py` |

## Tests

`tools/dev test --list all` names them; [DEVELOPING.md](DEVELOPING.md) says how they run.

| Folder | What |
| --- | --- |
| `tests/regression` | Player journeys through GT Mode, on every game and kind of save |
| `tests/rygar` | Rygar Edition, live and its rules alone |
| `tests/ai` | The computer's drivers, live and their thinking alone |
| `tests/pad` | The latch that keeps a press until the game has read it |
| `tests/mods` | What is made of a car mod's model, and which engine sounds can be played |
| `tests/tables` | The game's reader of its car and event tables, on every table of the disc |
| `tests/automation` | The automation server and its client |
| `tests/renderer`, `tests/shadercompiler` | Small C++ programs over parts of the renderer |
| `tests/hw`, `tests/vumath`, `tests/lowram` | The PS2's arithmetic and tables against reference models |
| `tests/launcher`, `tests/linux`, `tests/dev` | The launcher, the Linux build, `tools/dev` |
