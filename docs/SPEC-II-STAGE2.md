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
| A6 | GT Mode | Home, dealer, garage, event entry, race, save and reload, compared with the PCSX2 reference |

## 5. Ground rules (as in the plan)

- Nothing from the Spec II or Nenkai repositories is used. Everything comes from the user's discs.
- Retail stays untouched: new tools, a new `build/specii/` tree, a new CMake target. Shared HAL changes stay behind the build switch until both targets pass their checks.
- Retail `race_check` is run on every change to shared code.

## 6. Status (2026-12-06)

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
- The pre-race loading screen flashes noise for about a second.
- Syscalls 0x6B and 0x6F are not implemented (each is called once at boot).
