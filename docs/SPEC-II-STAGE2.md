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
- This is ahead-of-time translation, like the existing `tools/gen_recomp.py` and the VU1-to-C translation. Nothing is interpreted at run time, so the project's no-emulation rule holds.
- Memory stays as it is: guest address == host address (`src/hal/memory.*`). Loads and stores are plain pointer accesses, just as in decomp C today.
- Code is not executed from RAM. A store into the code range does nothing, so code patches must be applied before translation (section 3).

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

- **Source:** `SCUS_974.36` from the user's patched disc. Its program headers are flattened with `tools/core_beta_unpack.py`.
- **The start-up hook (0x68A480).**
  - At boot it writes about 55 words and rewrites 5 `jal`s in game code, then installs about 55 new functions.
  - A build tool runs the hook's installer offline with a tiny MIPS evaluator (build time only), records every write into the code range, and applies them to the image before translation.
  - Writes into data still happen at run time, because the hook's own code is translated like any other.
  - The plain beta is the same build without the hook.
- **Redistribution:** the translated hook is Spec II's own code. Whether it may ship inside our executable is the open question for TheAdmiester. Otherwise the Spec II build is generated on the user's machine from their disc (SPEC-II-SPIKE section 6).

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
