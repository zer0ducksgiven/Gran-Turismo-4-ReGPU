# Spec II Stage 2: design of the Spec II build (draft, 2026-12-06)

Goal: `gt4pc-specii.exe` boots the user's own Spec II 1.10 disc and plays GT Mode as PCSX2 does. It shares the host, HAL, renderer, audio and launcher with the retail `gt4pc.exe`. Inputs and measurements are in [SPEC-II-SPIKE.md](SPEC-II-SPIKE.md).

## 1. Approach: whole-program static recompilation first, decomp C second

Retail runs decomp C, with about 1,535 functions recompiled from MIPS. The two are glued by per-function C signatures. Most of retail's hard bugs came from that glue:
- float arguments in the wrong order;
- x87 leaks from float returns;
- pass-through `f12`/`t0`;
- void-vs-`v0` returns;
- 64-bit arguments.

For Spec II, about half the code has no retail C. So the bring-up build does it the other way round.

**Phase A: everything recompiled, one uniform ABI.**
- Every function in the Spec II image becomes C with a **context ABI**: `void f_XXXXXXXX(EeCtx* c)`.
  - `EeCtx` holds the full R5900 state: 128-bit GPRs, HI/LO and HI1/LO1, SA, FPRs, FCR31, ACC, VU0 `vf`/`vi`/Q/ACC.
  - A call is `f_X(c)`. Arguments and results stay in the registers where the EE put them, so no signatures exist between game functions. Every MIPS-to-C ABI bug class above disappears.
- This is ahead-of-time translation, like the existing `tools/gen_recomp.py` and the VU1-to-C translation. The one exception is code the exe must not carry: Spec II's own code runs in a small interpreter at run time (section 9).
- Memory stays as it is: guest address == host address (`src/hal/memory.*`). Loads and stores are plain pointer accesses, just as in decomp C today.
- Code is not executed from RAM. A function whose code in memory differs from what it was translated from is interpreted instead (section 9).

**Phase B: swap in C where it pays.**
- Functions whose MIPS is identical to retail (34% of bytes) can switch to decomp C, function by function or unit by unit, behind a C-ABI bridge.
- So can the overrides that carry port features: 360 Hz physics, uncapped races, cameras, ultrawide, wheel.
- `remap.csv` gives the addresses. A `GT4_RCX`-style switch can A/B any swapped function against its recompiled original.

## 2. The HAL boundary

Hardware is reached only through the HAL, as in retail: GS/VIF/DMA, IOP/SIF, kernel syscalls, VU0 micro mode, scratchpad, timers and the CD.

- **Retail natives reused through bridges.** Every Spec II function that retail replaces with a HAL native (found through `remap.csv`) is generated as a bridge, not a translation. The bridge reads arguments from `c` by the native's C signature (from the retail declarations, as `gen_recomp.py`'s `sig()` does), calls the native and writes `v0`/`v1`/`f0` back. There is one signature per HAL function, about 600, all already declared, and the bridges are generated.
- **Reverse bridges.** Native code that calls game functions by name (`func_XXXXXXXX` in HAL and override sources) links to a generated C-ABI shim. The shim loads the arguments into the calling thread's context and calls the recompiled function. Each host thread that runs game code owns an `EeCtx`, found through host TLS: `gt4s_ctx()` is host code, so game code still uses no `thread_local`.
- **Hardware the HAL doesn't cover yet.** The translator flags any function that:
  - contains `syscall`, `mfc0`/`mtc0`, cache ops or `sync.p`;
  - writes through a `lui 0x1000`/`0x1100`/`0x1200` base;
  - or uses VU0 micro calls (`vcallms`).
  Each flagged function either maps to a retail native through the remap or gets a hand-written one. The census of flagged functions is a Phase A deliverable.
- **Indirect calls.** `jalr` and jumps through registers go through a sorted table from guest address to translated function, generated with the code.
  - Data keeps the PS2 code addresses. That means no `RelocateCodePointers` for this build, and therefore none of its false-positive risk. In return, host code that calls a game function pointer needs the table, through `gt4s_call(addr)`.
  - Jump tables (`jr` through a loaded table) are recovered at translation time into `switch`es.

## 3. The Spec II image

- **Source:** `SCUS_974.36` from the user's patched disc. It is the GT4 Online beta's game (the beta's `CORE.GT4`, unpacked) with one changed code word (crt0's call of the hook) and the hook module at 0x68A480-0x68D14C, laid over unused beta data.
- **The start-up hook (0x68A480).**
  - At boot it rewrites 18 code words (5 `jal`s, nops, a `jr ra`, a branch and some float code), then registers its own functions and Adhoc natives. Settings can rewrite more words later.
  - `tools/specii_image.py` evaluates the installer offline (analysis only: `build/specii/hook_patches.txt`, `hook_runtime_patches.txt`).
- **What the exe is built from (2026-12-07):** the beta's own image, not Spec II's. `build/specii/image.bin` is the beta's `ram.bin` (`tools/core_beta_unpack.py` on its `CORE.GT4`), and the exe holds none of Spec II's code. Spec II's changes run from the player's disc at run time (section 9). Before this, the hook was translated into the exe with its start-up patches applied.

## 4. Milestones for Phase A

| | Deliverable | Done when |
|---|---|---|
| A1 | Image and function list | Hook patches applied; every function boundary and jump table known; translation coverage = 100% of reachable code |
| A2 | Translator | `tools/recomp_full.py` emits C for the whole image, which compiles with clang. It covers the full R5900 integer, 128-bit MMI, FPU and COP2 macro set. |
| A3 | Boundary | Hardware-touching functions census; bridges and reverse bridges generated; unresolved list = 0 |
| A4 | Link | `gt4pc-specii.exe` links against the shared host and HAL. `LoadGame` takes an ELF and a section table, and `kRamFirst` and the data window come from the image. |
| A5 | Boot | Title screen from the Spec II disc. Network, DNAS and LGAUD are stubbed. **Reached 2026-12-06.** |
| A6 | GT Mode | Home, dealer, garage, event entry, race, save and reload, compared with the PCSX2 reference. **Functional pass reached 2026-12-06** (section 7); compared with PCSX2 (section 8). |

## 5. Ground rules (as in the plan)

- Nothing from the Spec II or Nenkai repositories is used. Everything comes from the user's discs.
- Retail stays untouched: new tools, a new `build/specii/` tree, a new CMake target. Shared HAL changes stay behind the build switch until both targets pass their checks.
- Retail `race_check` is run on every change to shared code.

## 6. Status (2026-12-06, title screen)

A5 is reached. `gt4pc-specii.exe` boots the Spec II 1.10 disc through the logo, the intro movie, the memory-card checks, name entry and the "Welcome to Gran Turismo 4 Spec II" notice, and arrives at the spec-II title screen.

Runtime pieces this needed (all in `src/specii/rt/`, or in HAL code behind `GT4_SPECII`):
- di/ei tracked per context.
- KSEG0/KSEG1 mirrors and the register windows.
- Native SIF RPC.
- DelayThread on a kernel alarm.
- IOP module loads only logged.
- Pad version 0x320.
- Mid-function entries from code constants.
- Host-unwinding setjmp/longjmp: `SETJMP_ADDRS` in `tools/recomp_full.py`, and the longjmp override in `rt/sdk.c`.

A race starts too. Arcade Single Race works through course and car selection, driving options and the pre-race entry list, onto the Nürburgring Nordschleife with the full HUD; the car drives. The fix was the SDK's alarms: Spec II's crt0 installs a kernel routine as syscall 0xFC (through 0x5A/0x5B), and 0xFC/0xFD take SetAlarm's and ReleaseAlarm's arguments. The runtime maps them to the kernel's 0x18/0x19. Without that, the IPU image decoder (retail 0x0054C8F0) never got its timeout alarm, and every load that decodes a picture spun forever.

Pad route (saved data): Cross at 12, 20, 26, 34, 40 and 46 s; right at 55; Cross at 59, 65, 71, 77 and 92; throttle from about 100 s. `tools/specii_dump.sh` symbolises the watchdog's thread dump.

Open issues:
- The pre-race loading screen flashed noise for about a second. Not seen since the GT Mode fixes (section 7): dense captures of both loads on the Arcade route and of the GT Mode load show none.
- Syscalls 0x6B and 0x6F are not implemented (each is called once at boot).

## 7. GT Mode (2026-12-06)

Every A6 item works on a copy of a saved card. Section 8 has the PCSX2 side-by-side.
- **Dealer:** Used Car Showroom, buying a Honda Civic 1500 3door CX '79, then the autosave.
- **License Center:** B-1 runs to the finish line and gives the result and Retry.
- **Event entry:** Beginner Events > Sunday Cup (Autumn Ring Mini Reverse) with the Civic.
- **Race:** 2 laps, 6 cars, then results, replay, prize (6th place, Cr.300) and the event page. Back on the map, the day counter and credits have moved on, and the autosave writes the card.
- **Reload:** booting from that card brings back Cr.6,951 and day 4. Home, the garage list and the manual Save from Home (OK, then confirmation) all work.

Runtime pieces this needed:
- **Spin loops (`E_SPIN`).** clang hoists the load out of a loop that polls a device register, which turns the loop into `jmp .`. One such loop was thread 20's IPU reset wait (0x519800 → 0x516E30), and it made about one boot in five hang. `tools/recomp_full.py` now emits `E_SPIN()` on every backward branch whose loop body has no stores (3542 loops). That is a compiler memory barrier plus `KernelPoll`, so the cooperative kernel can deliver VBLANK and alarms.
- **VIF0 / DMA channel 0 (`E_SW_IO`).** Spec II's VU0 batch routine (0x0059A3A0, which has no retail twin) does three things:
  - it kicks a channel-0 chain of UNPACKs with the i bit on each batch's last code;
  - it waits for the VIF0 interrupt stall (STAT & 0xC00);
  - it runs `vcallms` and then writes FBRST = STC.

  So in functions that build a `0x1000xxxx` address, the translator wraps each `sw` in `E_SW_IO`. A store to the VIF0 registers or the channel-0 page calls `gt4_vif0_store`, which drives a resumable channel-0 tag walker (src/hal/dmac.cpp, `GT4_SPECII`) on the game's own thread:
  - the walker stops at an i-bit code;
  - `hal::Vif0Interrupt` sets STAT, CODE and FBRST and raises INTC 4;
  - STC resumes the walk, and the end of the chain raises the channel-0 DMAC interrupt.

  VIF0 also gained the generic UNPACK formats, TTE delivery of the tag's upper half, and a pending buffer, so MPG data split across REF blocks stays with its code.
- **Autodrive.** `GT4_AUTODRIVE=1` gives the player's car to the B-spec driver, as in retail. It is a wrapper in `src/specii/rt/race.c` around 0x0020F8B0 (`getEachEntrantInfo_TypicalRace`), listed in `host_overrides.txt`.

Pad routes, with `MC` set to a card holding the Civic save. Cross at 12 s skips the movie. With this save, Cross at about 28 s enters the License Center, which is where the map cursor resumes.
- **Sunday Cup:** `12:cross,26:down,28:cross,31:triangle,35:right,38:cross,43:cross,48:cross`, then Cross every 4 s from 52 to 76 s. The race starts at about 95 s, and with `GT4_AUTODRIVE=1` it finishes at about 225 s. Cross at 230 and 236 s, Start at 250 s (leaves the replay), Cross at 262 s (prize OK), then Triangle to go back to the map.
- **Home:** `12:cross,26:down,30:up,32:cross`. Garage is the default icon. Save is `right, down, down, down, cross`.

## 8. PCSX2 comparison (2026-12-06)

The reference is the portable PCSX2 in `build/pcsx2_ref`, driven over PINE (`tools/pcsx2_pine.py`) with a folder copy of the same card.
- **Pad:** Spec II's pad buffer is at `0x0089B0C0`; `GT4_PAD_BUF=0089B0C0` points `tools/pcsx2_drive.py` there.
- **Folder memcards:** these need a `_pcsx2_superblock` file, the first 8448 bytes of a formatted `.ps2` card. Without it the game finds no save.
- **Autodrive:** in PCSX2, `w32 0x20F920 24020001` replaces the `jal` to `IsBSpecRace` with `li v0,1`.
- **Shots:** load a state, wait a set delay, then take the shot, all over one PINE connection. At NominalScalar 0.1 the states carry no screenshot.

Same as PCSX2:
- Map, Home, Garage, the Beginner Events list, the regulations dialog, the Sunday Cup page and the pre-race list.
- The race: scenery, HUD, gear and speed at matched race clocks, and the first split.
- The player's finish time: 2'02.977 on both.
- Results, the prize (Cr.300) and the GT-logo loading screen.

Fixed: **the start-of-race camera cut** (Sunday Cup, race clock 0'01.98). PCSX2 holds the grandstand picture and crossfades into the cockpit by about 0'02.37. The port showed a red frame, then a cockpit fading up from dark with a magenta block top left. There were three causes:
- **Renderer in-between pictures in the race.** The renderer keeps them out of races by the race loop's `gt4_hfr_shown` stamps. Spec II runs the game's own loop, so `rt/race.c` wraps `RaceBase::updateRace` (0x0026CF58) and calls `gt4_race_step_mark` once a step. That also gives Spec II races `GT4_VIDEO` capture.
- **Snapshot pages into a phantom buffer.** The snapshot is retail's: FBW 0 page draws that copy the picture's R, G and B into the alpha bytes of buffers 0, 2240 and 4480. Spec II clears two buffers with one 640x448 sprite whose Z buffer sits one page into the frame (frame 0 / Z 32, frame 2240 / Z 2272). That Z buffer marked page 1 as the start of a 640-wide buffer, so `PageIntoBuffer` drew pages 1-69 into a target at fbp 32. Only page 0 landed, and that page was the magenta block. A Z buffer inside its own frame buffer's first row of pages no longer counts as a buffer (`GT4_SPECII`).
- **Alpha bytes read from the wrong target.** The same 448-line clear left buffer 2240's pages recorded as drawn by buffer 0, so the crossfade's PSMT8H read of 2240 took buffer 0's alpha, and the old picture lost its green. `GpuPage` now finds PSMT8H indices in the last draw that wrote a page's alpha bytes (`g_pageAlphaDrawn`, `GT4_SPECII`).

Minor differences remain. The port's capture sits about 2 px lower, and the red minimap dot blinks in a different phase.

### Second round (2026-12-06): GT Auto, dealers, License Center, Home

Same as PCSX2: GT Auto (menu, Car Wash with the wash animation and its workers, Paint Booth's "no other colours" error, Wheel Shop categories, brands and the wheel picker), the Italian Showroom, the Alfa Romeo dealer (its backdrop photos are a slideshow), New Cars, the colour picker, the Tune Shop and its "cannot be tuned here" error, the License Center, the B license list, the B-1 page and the B-1 test itself, and Home, Game Status, Options and Race Settings.

Fixed:
- **Car wash crash.** The port died with an access violation and no log about 7 s into a wash. It was a host stack overflow. The Adhoc interpreter `hThread::execute0` (0x00505A40) dispatches with computed gotos into label addresses it stores in the object. The translator sent each such `jr` through `gt4s_jump`, which re-entered the function through its entry switch as a new host call, one per script instruction. `tools/recomp_full.py` now makes a `jr` to one of the function's own mid-function entries a local `goto` (a `switch` over those entries, `gt4s_jump` for anything else).
  - The crash handler said nothing because it overflowed the stack again. Guest threads now get `SetThreadStackGuarantee(64 KB)`, the handler flushes its first lines at once, and after a stack overflow it logs the outermost code addresses (what recursed).
- **License Analyzer graph.** It showed stale pictures in every other 64-pixel column and had no grid lines. There were two causes:
  - The graph buffer (frame 6720, 640x256) is cleared by 64-wide sprites on every other page column, with the Z buffer at 6752, one page into the frame. On the GS their Z24 = 0 writes clear the columns in between. `ZInFrameWrites` (gs.cpp, `GT4_SPECII`) adds those Z writes as colour sprites, page by page. It covers sprites with Z written, ZTST ALWAYS, and Z 1..FBW pages into the frame.
  - The renderer did not draw lines (PRIM 1 and 2) at all. They are now quads one GS pixel wide across the major axis. Retail race_check still passes.
- **Memory card free space.** Photo Lab showed 7998KB free where PCSX2 shows 6436KB. The card's GetInfo always answered 8000 free clusters. `iop_mc.cpp` now counts the card folder: files in whole 1 KB clusters, directories at a cluster per two entries. This is shared code, so retail saves see it too.

Also the same as PCSX2: Diary, Photo Lab, the Early 90s Used Car Showroom and its car page, Spec II's Power and Speed page, the Jukebox library, and the Event Synthesizer's "International B License required" error.

## 9. The clean build: Spec II's code is interpreted (2026-12-07)

`gt4pc-specii.exe` is translated from the GT4 Online beta's own game (Sony's code, as retail's is), so it contains nothing of Spec II. Spec II's own code comes from the player's disc and runs in an interpreter. That is crt0's changed call, the hook module and every function the hook rewrites.

Build:
- `build/specii/image.bin` = the beta's `ram.bin` (`py -3 tools/core_beta_unpack.py <beta CORE.GT4> <dir>`, then copy `ram.bin`).
- `py -3 tools/specii_funcs.py` finds the functions (code range 0x100000-0x65FBBC only). Then `bash build/specii/loop.sh` as before.
- The function list matches the Spec II-era one except 0x20B590. Spec II turns its second word into `jr ra`; the beta's whole function is now translated.

How it works:
- **Hashes.** `tools/recomp_full.py` writes, per function, the range `[lo, hi)` its translated instructions span (flow items and delay slots) and an FNV-1a hash of the image's words there (`gt4s_fnrange` in `functable.c`).
- **Shadow and scan.** The loader (`specii_game.cpp`) puts the disc's code below `kRamFirst` into a shadow buffer (`gt4s_code_put`), since nothing is mapped there. It then hashes every function against what was loaded (`gt4s_code_scan`). A mismatch makes the function dirty. On the 1.10 disc that is crt0 only (0x100008).
- **Hand-over.** Every translated function and entry stub starts with `E_DIRTY(idx, addr)`. A dirty one hands over to `gt4s_interp(c, addr)` (`src/specii/rt/interp.c`).
- **Interpreter.** It uses the same E_* macros as the translation, so the instruction meanings live in one header.
  - Loads, stores and instruction fetch below 0x600000 go to the shadow.
  - A store into the code range re-hashes the functions that contain it. That is how the hook's start-up patches make their 10 functions dirty at boot: 0x5225B0, 0x23F3E0, 0x121650, 0x14D560, 0x131D40, 0x240008, 0x20B590, 0x20B718, 0x212CD8 and 0x27E420. A later toggle can make a function clean again. Every change is logged as `specii: interpreting ...` or `specii: translation back for ...`.
- **Calls and returns.**
  - Calls from interpreted code go to translations when there are some (`jal` into main runs the game translated).
  - A `jr` to the return address the interpreted function was entered with ends it.
  - A `j`/`jr` to another translated function becomes a call of that translation, which returns where the interpreted function would.
  - setjmp calls take the host buffer in the interpreter's own frame, as the translation does.
- **No translation.** `gt4s_call_miss` and `gt4s_bad_jump` interpret any RAM address with no translation, such as the hook module and its natives.
- **Profile.** The interpreter logs `specii: interpreted N M instructions; most from ...` every 20M instructions. A 40 s boot interprets under 20M.

Checks:
- `py -3 tools/specii_xtest.py --gen build/specii/gen_plain --interp` runs the differential test's cases in the interpreter, with every function marked dirty, against the Python reference CPU. Make `gen_plain` with `recomp_full.py --host-overrides none --out build/specii/gen_plain`.
  - 3000 cases: 0 mismatches.
  - The same cases on the translation: 0 mismatches.
  - The hook itself uses only integer, load/store (`ld`/`sd`/`ldl`/`ldr`), a few FPU and branch instructions.

Differences from the old build:
- The hook's run-time toggles now take effect. The old build recorded them (`rt/hook_patch.c`, removed) but never applied them.
- A function that becomes dirty while it is running on some thread finishes that call translated. The next call is interpreted.

## 10. Keyboard and mouse (2026-12-07)

Retail's PC controls hang on hooks in retail's game code, so the Spec II build had none of them. They are now wrappers around the beta's own functions, all listed in `host_overrides.txt`.

**Driving keys.** The keyboard switches from menu keys to driving keys (W accelerate, S brake, A/D steer and so on) only while the race reports its steps through `gt4_pad_race_step`. Retail's `RaceBase::updateRace` override makes that call. In Spec II it is the wrapper of 0x0026CF58 in `rt/race.c`. The beta's race keeps the mode at +0xD8C and the paused flag at +0xE0C, where retail has +0xCC8 and +0xD48.

**Mouse.** The hooks are in `rt/mouse.c`, with each beta address and offset next to the retail one it replaces:

| Beta | Retail | What it does for the mouse |
|---|---|---|
| 0x0051DB70 | 0x005534E0 | The USB mouse report: the left button while the UI shows its pointer |
| 0x003C8248 | 0x00252A50 | Places the cursor where the mouse is; hovering moves the focus; Cross taps on plain widgets |
| 0x003A8888 | 0x0022FFD0 | Shows the pointer and lets it hit-test on every page with a cursor model, while the mouse is in use |
| 0x003A98D8 | 0x00230CF8 | Stops the cursor gliding back to the focus |
| 0x001FDB58 | 0x003EBF40 | Race pause menus: the button under the pointer takes the focus |
| 0x0043ED10 | 0x002D3610 | The GT Mode map scrolls at the screen's edges |
| 0x003AA4F0 | 0x002318C0 | Select boxes (a dealer's car strip, lists): hovering any row picks it; the wheel steps a horizontal box |

Two of the beta's differences matter here:
- **Pointer flags.** The beta's pointer-shown flag is +0x1D40, not +0x1D48. Its +0x1D48 is a "free pointer" page flag, the reverse of retail's lock. On pages without that flag the pointer follows the focus, and the hit test and cursor placement are off. The wrappers set both flags while the mouse is in use.
- **Clicks.** The beta's pointer code turns a left-button press into a Return key at once. A page that Return opens then takes the release, which left the old window grabbing the widget. So a widget with no button handler of its own gets a Cross tap on release, as in retail. Only buttons get the UI's own mouse press, and a grab still left a frame after a release is cleared.

**Tests.** `GT4_INPUT` now also takes `t:@X/Y` (move the mouse to X, Y as fractions of the window) and `t:@click` / `t:@rclick`. These are posted to the window as Windows mouse messages, so hidden runs drive the mouse too. The code is in `hal/iop_pad.cpp`, shared with retail.

All on the Civic card (`specii_run/mc_car`):
- **License Center:** hovering changes the icon and its description, and clicking A License gives the game's "must pass B License first". The dialog's OK closes it, clicking B License opens its tests, hovering over a test changes its info, and a right click goes back.
- **GT Mode map:** it scrolls at the right and top edges.
- **Race pause menu:** Esc pauses it, and hovering moves the highlight.
- **Peugeot's New Cars (from the map, France, Peugeot, by mouse clicks):** hovering over a car in the strip selects it.

`GT4_MOUSE_LOG=1` logs the cursor and each hover, and `GT4_MOUSE_LOG_FRAMES=1` logs the root window's pointer state every frame.

**The arrow's tilt.** In mouse mode the arrow is held at the PS2's resting tilt of -22.5 degrees, as retail does (`ui_rootwindow.c`). Spec II's root window draws the angle from +0x6F4 (retail sz + 8, 0x70C). The glide that would ease the arrow to that angle is skipped in mouse mode, so without this the arrow pointed straight up. PCSX2's arrow on the Spec II map (state slot 5) leans like this.

## 11. Ultracam and the look camera (2026-12-07)

Retail hands each race picture's projection and view to `hal/chase_camera.cpp` and `hal/look_camera.cpp` from its race-draw override (`func_0033EAB8`). The beta's race draw, 0x001EB0F8, is translated as it is. So `rt/camera.c` wraps the two camera virtuals that the draw calls:
- 0x002378E8, the projection (retail 0x00373490);
- 0x002379A0, the view (retail 0x00373548).

These virtuals are also called from other draws. The wrappers act only for the return addresses inside the race draw: 0x1EB1F4 for the projection and 0x1EB234 for the view.

**Matrix stack.** The top of the matrix stack is VU0 vf28..vf31. The wrappers read and write it directly; the beta's own setter also marks the scratchpad byte 0x70002000. A `Call()` into the game would not work here, because it restores the whole context and so would undo the write.

**Beta offsets [retail]:**
- Camera manager: window index +0xA4C [0x9BC]. The windows start at +0x10 and are 0x1B4 apart [0x19C].
- Camera window:
  - override mode +0x14C [0x134];
  - replay/TV +0x150 [0x138];
  - cams[0] +0x160 [0x148].
- The camera's entry car is at +0x190 [0x18C]. Its Automobile is at entry car +0x18.
- Automobile getters, 0x00205218..0x00205338: blend factor t + [+0x574].
  - Position: current/previous x 0x910/0x8F4, y 0x914/0x8F8, z 0x918/0x8FC.
  - Body angles: current 0x928/0x92C/0x930, previous 0x68C/0x690/0x694. The last of each is the heading.
- Spec II has no in-between pictures. The springs step once per race step (`gt4s_camera_step` from the 0x26CF58 wrapper).

**Spec II's view cycle.** Spec II changes the view cycle with its own hook (the ring at 0x68D020: ids 0, 1, 6, 7, 0x12, 0x14). Its chase view is 6.2 m behind the car, so it still counts as a chase view (class 2). Select on it turns Ultracam on, and the next Select turns Ultracam off and moves on to Spec II's next view.

**Tests** (Sunday Cup, `GT4_AUTODRIVE=1`, `GT4_CHASELOG=1`): Select at 104, 110, 116, 122 and 128 s steps through:
1. the gauge view;
2. Spec II's chase view;
3. Ultracam;
4. the hood view;
5. Spec II's second hood view.

A push of the right stick (`rx-`/`rx+`) swings the look round the car in both the chase view and Ultracam. `GT4_CHASELOG` logs the camera, its window and its car once a second as `specii camera:`.

## 12. Scenery through the bridge in B-4 (2026-12-07)

License B-4 (Nissan Silvia Q's S14, Deep Forest) showed a dark green strip, the backdrop's hillside, across the bridge past the start; PCSX2 has none. After the backdrop, Spec II clears the race's Z buffer (2240) by drawing colour 0 into its pages in 64-wide sprites (frame 2240, Z 2272). The renderer keeps Z buffers as their own resources, so the clear only reached a colour target, the Z buffer kept the hillside's depths, and the bridge failed GEQUAL behind them. `FrameIntoDepth` (src/hal/gs.cpp, `GT4_SPECII`) now also writes the depths of a plain colour sprite drawn into the pages of the Z buffer the scene last tested against, the colour as Z; with `ZInFrameWrites` that covers both halves of the clear. B-4 matches PCSX2 at the start and the gantry, and the Sunday Cup is unchanged.

## 13. The intro movie, the window title (2026-12-07)

**The intro movie** opened (`mpg: open`) but showed black, then grey, at about a picture a second. Two costs, both retail's solved ones:
- **Every IPU access was an exception.** The IPU's pages (0x10002000, the FIFOs at 0x10007000, the channel page 0x1000B000, the DMAC control page 0x1000E000) are no-access, and `src/hal/ipu.cpp` emulates each faulting instruction. Retail's libmpeg calls `gt4_ipu_rd`/`gt4_ipu_wr` instead (tools/fix_ipu_access.py); Spec II's is translated beta code. `tools/recomp_full.py` now emits `E_LW_IO`, `E_LWU_IO`, `E_LD_IO`, `E_LOAD0_IO`, `E_SW_IO`, `E_SD_IO`, `E_LQ_IO` and `E_SQ_IO` (`src/specii/ee_ctx.h`) in every function that makes a 0x1000xxxx base, counting a `lui` in a delay slot (libmpeg's command wrappers, 0x5400F0 and 0x539C98, have theirs there). Those go to `hal/ipu.cpp` directly for the four pages, as plain memory elsewhere.
- **Skipping a picture stepped through it a byte at a time**, two IPU commands per byte. `rt/movie.c` wraps next_start_code (0x0053A300, retail 0x00563868) as retail's override does: byte-align, then `gt4_ipu_seek_start_code` steps on the IPU core, and the game's loop finishes only when the data on hand runs out.

The movie now decodes 30 pictures a second, every second (counted from the CSC commands, 9-29 s), from the Polyphony Digital logo into the credits. License B-4 is unchanged.

**The window title** is `GT4 Spec II PC` in the Spec II exe (`GT4_WINDOW_TITLE`, src/host/presenter.cpp).

**The arrow after the main menu.** Quitting GT Mode (Triangle, Yes) and coming back left a cursor glide on (+0x1D38) aimed at 0, so each frame the game eased the arrow from the -22.5 degrees rt/mouse.c sets towards upright (drawn at -13.2). In mouse mode the root window's frame wrapper (0x3A8888) now clears the glide too. `GT4_MOUSE_LOG_FRAMES` logs the angle (+0x6F4) and the glide's target (+0x1D2C).

The arrow measured about 35 degrees left of vertical in both PCSX2 (GT Mode map, Home) and the port in mouse mode (map, License Center, B license list).

## 14. Uncapped races (2026-12-08)

Spec II's races were locked at 60 pictures a second whatever the frame rate cap said: the beta's own frame loop (0x00100F18) waits for every VBLANK. `rt/hfr.c` replaces it with a port of retail's race loop (`func_001016E8`):
- one simulation step a VBLANK (update list 0x0065FD28), then the step's first picture (render list 0x0065FD68) and its flip (0x00353BC8);
- in a race, more pictures until the next VBLANK: n a step with frame interpolation, or one after another (`gt4_race_free`, physics above 60 Hz or `GT4_RACE_FREE=1`), each drawn at the t the screen will be at when it is shown;
- the race draw (0x001EB0F8) adds the loop's t to its own, as retail's does. The flip's VBLANK wait (0x0059EAF0) is skipped for the in-between pictures.

`rt/race.c` counts the running steps (updateRace, 0x0026CF58) for the loop. `rt/camera.c` blends the race camera between two steps as retail's `hfr_projection`/`hfr_view` do: the rig at t when it reproduces the step's own view, otherwise the previous and current views, never across a cut.

Two details:
- **The camera to track** is the manager's active one, from its getter 0x00237B58 (window +0x144), not cams[0]: the TV, replay and intro directors switch it while cams[0] stays.
- **The lateness counter.** The beta's flip counts frames since a late one (0x6657BC, late flag 0x6657B8) from its VBLANK wait, and race drawing reads it (0x00353E78, under 4 = recently late). A later picture's flip waits for nothing and would count as on time, switching that mode inside a step, so `LaterPicture` puts both words back.

**The EE's float ops are inlined** (`src/specii/ee_fpu_inline.h`): as calls, add/sub/mul/conversions were 45% of a race step's EE time. They are still bit for bit. The multiply's slow path, the Booth tree, is skipped when the second operand's low 16 mantissa bits are clear. That was checked for every first operand against each of the 256 such second operands: no result changes. It is not symmetric: with the first operand's low bits clear, results do change.

**Picture timing** (src/hal/gs.cpp, retail too). Each picture's t was timed from its start plus the smoothed time between starts. But the VIF/VU1/GS pipeline closes the pictures evenly, about 3 ms apart in a Sunday Cup, however unevenly the EE starts them. Spec II's longer step left a third of a step of motion between a step's last picture and the next step's first. `gt4_race_free_t` now predicts each picture's close: the pictures ahead of it close a smoothed close interval apart after the last close, and a picture into an idle pipeline closes its smoothed idle latency after its start. `gt4_race_free_wait` also keeps at most 3 pictures in the pipeline (`GT4_FREE_AHEAD`); an unlimited queue held 7, 15 ms of latency. `GT4_FREE_START=1` brings back the old timing, and `GT4_FREE_LOG=1` logs starts, predicted closes and actual closes.

**Measured** with `GT4_SHOT_SEQ`, as the mean change from one shown picture to the next:
- Spec II Sunday Cup: was 4 to 18 (a full step's jump after each step), now 13.5 to 15.7.
- Retail Tsukuba: was 4.5/7.4 alternating, now about 6, with a few clamped pictures at pipeline stalls.

Throughput is unchanged: Spec II about 230 pictures a second, retail about 300. Both are VU1-bound, and no VBLANK is missed.

## 15. 360 Hz physics (2026-12-08)

Spec II's cars stepped at 60 Hz whatever the physics rate setting said: retail's ticks live in its decomp overrides (docs/PHYSICS-360HZ.md), which the beta's code never reached. The same schedule now runs on the beta's twins.

- **The conductor step** 0x002106E0 [retail func_0034DB30] is `rt/physics.c`. At 60 Hz, in network races, for the solitary step and behind the network wait gate it calls the translation as is. Above 60 Hz a C version of the beta's step runs its passes as retail's override does: the frame's passes before the physics once, the physics n times (each car stepping spd/(60n)), the control stage and the frame counters on the first tick, gear choice, car awareness and the surface report on the last, the rest once after. The beta's step differs from retail's in a few places, all kept: the steering/slip/aids/drivetrain passes run car by car (skipping state 4), a part list (0x0025D468/0x0025CDC8) runs after 0x0021D2E8, and the rubber band's switch has five cases.
- **The aids scale three values in place** from what the control stage sets once a frame: the throttle (+0x5B8), the brake (+0x5B0, clamped down, the beta's own) and each wheel's factor (+0x164 + w*0xF4 + 0x64). Each later tick starts from the first tick's.
- **The nested fixes** are in `rt/physics_nested.c`, all the translation at 60 Hz: the car's step (0x00229D38), the engine pass's frame counters (with the beta's own 0x00222E00 and +0x7A4), the aid hold counter, gear choice, the 30-frame sampler and hold counter, the turbo levels, the impact record, the shove, the surface report, the main dynamics' two halves (0x00204FA8), the replay rate tag (the loaders and savers with the header in a1) and `RaceBase::setRunMode` (0x0026ACD0) clearing the ticks' carry.
- **Two changes are made in the translation** by tools/recomp_full.py rather than by hand: `src/specii/tick_dt.txt` makes the 1/60 s of four springs (traction control, two springs, the cockpit wheel) a tick, and `src/specii/gen_patches.txt` adds two lines to the wheel contact 0x0022E158 so its air test uses the PS2's 60 Hz step from the state a frame ago, as retail's does.

**Checks** (Sunday Cup with the Civic, `GT4_AUTODRIVE=1`):
- `GT4_PHYS_FORCE=1` runs the C step and the rewritten functions at 60 Hz. The race finishes in 2'02.977 (winner 1'52.477), exactly the translation's and PCSX2's time, so the C step matches the translation call for call.
- At 360 Hz the race finishes in the same order. The winner is 8 ms quicker (1'52.469) and the player 0.9 s quicker (2'02.082). Its replay plays at 360 Hz.
- Uncapped, 360 Hz gives 137 to 185 pictures a second against 143 to 192 at 60 Hz, with no VBLANK missed.
