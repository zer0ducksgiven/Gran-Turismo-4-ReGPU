# Running GT4 ReGPU on macOS (and later Linux) natively

Plan drafted 2026-12-19. Test bench: the user's MacBook Air M1, reached over the network.

## Decisions (user, 2026-12-19)

| Question | Choice |
|---|---|
| First milestone | Try today's Windows build through Wine first, then go native |
| How the game code runs | Native Apple Silicon (arm64), not Rosetta |
| Graphics | SDL3 GPU (Metal on Mac, Vulkan on Linux, D3D12 on Windows), shaders converted by SDL_shadercross |
| Windows afterwards | Decide later, once the new renderer can be compared with D3D12 |
| Windows, input, sound, timing | SDL3 |
| Linux | Mac first; keep the shared code Linux-ready; native Linux after Mac |
| Mac release | Unsigned zip for now (players clear the quarantine flag once) |
| First Mac build includes | The launcher, and controllers with DualSense effects. Wheels/force feedback, co-op and Discord come later |

## What ties the port to Windows today

- **Game memory below 2 GB.** The 64-bit build compiles the game for x32 (64-bit code, 4-byte pointers;
  `tools/x64_obj.py`), so every address the game sees is a real address below 2 GB. On Apple Silicon a
  native app cannot map memory below 4 GB: `__PAGEZERO` must be 4 GB, and Apple calls changing it
  unsupported. **This is the one hard problem.** The game's memory has to live somewhere else and every
  game address must be offset by a base.
- **SSE instructions** in generated code: `src/game/runtime/recomp_gen*.c` (~3,000 uses each),
  `src/hal/vu1_fast.cpp`, `vu1_gen.cpp`, `vu0_gen.cpp`, `src/vumath`. SSE2 to SSE4.1 only (blend,
  mullo_epi32, insert, cvtepu8...). MXCSR is set for VU maths (flush-to-zero, rounding).
- **Win32 / D3D12:** 19 host and 26 hal files include `windows.h`.
  - D3D12/DXGI (renderer, presenter): one 707-line HLSL file. No compute shaders, no ROVs, no
    bindless resources. It uses SV_Depth, discard, clip distances, MSAA resolves, readbacks, two
    ExecuteIndirect calls and placed resources.
  - Input: XInput, DirectInput (wheels), the DS4/DualSense HID reader.
  - Audio: WASAPI (one file).
  - System: threads and events, `CreateFile` I/O (29 files), `VirtualAlloc`, sockets (co-op,
    telemetry), named pipes (Discord), the crash handler (vectored exceptions).
- **Launcher:** .NET with Photino, which already runs on Linux (WebKitGTK) and supports macOS (WKWebView).

## Phases

### 0. Test bench (first)
SSH from this PC to the MacBook with key login. On the Mac:
- Xcode Command Line Tools, Homebrew, cmake, ninja, Python 3, LLVM if Apple's clang falls short, SDL3.
- A copy of the user's GT4 disc image.
- A run script like the Windows ones: hidden window, GT4_SHOT pictures and logs copied back here.
Screenshots come from the game itself (GT4_SHOT), so there are no screen-recording permissions to grant.

### 1. Wine baseline (about a day, no code)
Run the released 0.8.2 Windows build on the Mac through CrossOver (trial) or Apple's Game Porting
Toolkit (D3DMetal translates D3D12). Measure fps in a race, check the picture, pads and sound.
This gives a speed target for the native build, and possibly a stop-gap for Mac players.

### 2. Low-memory check and address design (short spike)
- On the Mac, confirm that an arm64 program cannot map below 4 GB. Expected; one small test program.
- Prototype the address step on one game file: every game pointer becomes
  `game_base + zero_extend(32-bit address)`. Two ways to get there:
  - an LLVM IR pass after clang's i686 front end (the same place `x64_obj.retarget` works now);
  - clang's `arm64_32` (ILP32 AArch64) code generator plus a base added on loads and stores.
- Measure the cost: one extra add per memory access, with the base kept in a register.

### 3. Game code on arm64 (the biggest job)
- The address pass across all ~30,000 game objects. Covers loads/stores, `ptrtoint`/`inttoptr`,
  function pointers (game addresses to host functions: a table, as recompiled calls use now),
  and memcpy/memset.
- Host-game boundary: host code turns game addresses into host pointers through one helper.
  LowAlloc gives game addresses; GT4_GAME_ABI calls follow the AArch64 convention.
- SSE to NEON: `sse2neon` or SIMDe for the generated code. MXCSR settings become FPCR (flush to zero,
  rounding mode). Check min/max NaN rules and that no fused multiply-add sneaks in (`-ffp-contract=off`).
- Proof it matches Windows:
  - the 16-car physics trace bit-identical to the Windows build (`phys_trace` tools);
  - the George V replay demo and licence demos still decrypt and play (exact EE float maths);
  - VU1 checks (`tools/native_check.cpp`) pass.

### 4. Platform layer on SDL3
A thin `src/platform` interface with a Win32 version (today's code, moved) and an SDL3 version:
- window and fullscreen;
- timing, threads and events;
- files (the CreateFile users);
- reserving and committing memory;
- sockets (BSD);
- crash reports (signals instead of vectored exceptions);
- audio (an SDL audio stream in place of WASAPI);
- input: SDL gamepads with rumble and DualSense trigger effects, and the keyboard.
Windows keeps its own path until the SDL3 one is proven there too.

### 5. Renderer on SDL3 GPU
- Port `gs_renderer.cpp` and the presenter. `gs.hlsl` goes through SDL_shadercross (HLSL to SPIR-V to MSL).
- Readbacks (lamp flares, photos) become download transfers.
- MSAA resolves become resolve targets; ExecuteIndirect becomes indirect draws.
- Placed resources become plain textures, with a texture budget.
- Compare against D3D12 with `tools/render_compare.py` and race screenshots, then against PCSX2.
- After that, decide whether Windows moves to it (see Decisions).

### 6. Launcher and package
- Photino on macOS with a `.app` bundle.
- The game path, disc picker, settings and mods tabs.
- Hide Windows-only rows: Spec II 32-bit, triple screens, VR, HDR, wheels until they work.
- An unsigned zip from the release script, with a README line on clearing quarantine
  (`xattr -dr com.apple.quarantine`).

### 7. Later
Wheels and force feedback through SDL haptics, co-op and Discord (Unix socket), native Linux
(SDL3 + Vulkan; needs a real Linux GPU to test), Spec II/Vspec on Mac.

## Risks
- **The address pass.** Any pointer the pass misses crashes, or worse, reads the wrong memory.
  `tools/abi_scan.py` and the x64 experience (about 35 faults found) suggest a similar shake-out.
- **Float exactness on ARM.** Replays and physics must stay bit-identical. The exact EE float code is
  portable C, but the SSE-to-NEON translation of VU maths has to keep flush-to-zero and rounding.
- **M1 Air speed.** The game thread at 360 Hz physics and VU1 on 4 performance cores, with no fan
  (it throttles). Start at render scale 1 or 2; check RAM (8 or 16 GB).
- **SDL3 GPU gaps.** It has no placed or aliased resources, and its push-constant model differs.
  Video memory use needs watching (see the video memory fix notes).

## Test bench access (user, 2026-12-19)
- MacBook Air M1, **8 GB**: keep test runs one at a time, render scale 1-2.
- SSH with key login from the Windows PC (the target is `GT4_MAC`, user@host), macOS 27.0.1. The owner has their own screen sharing.
- Already there: Xcode Command Line Tools, Homebrew (user-owned, `/opt/homebrew/bin/brew`) with cmake, ninja and Python 3.12, and CrossOver. About 26 GB free. sudo needs a password, so installs go through Homebrew or into the home folder.
- All developer tools may be installed (Xcode CLT, Homebrew, cmake, ninja, Python, LLVM, SDL3, .NET SDK).
- The disc image is copied from this PC over SSH, for testing only.

## Phase 1 result: Wine baseline (2026-12-19)
- **Build:** main f09bd92 (0.8.2 plus PR 18), the Windows x64 exe unchanged.
- **Setup:** CrossOver 26 on macOS 27.0.1, M1 8 GB. Bottle `GT4ReGPU` (win10_64), D3DMetal (`CX_GRAPHICS_BACKEND=d3dmetal`), MS `d3dcompiler_47.dll` with `WINEDLLOVERRIDES=d3dcompiler_47=n`.
- **Test scripts:** `~/gt4test/run.sh` starts a run; `~/gt4test/gui.sh` runs it inside the desktop session through a launchd job, because from plain SSH `CreateWindow` fails (error 1400).
- **Works:** boot, title, attract demo, a Tsukuba direct race. The game's below-2 GB memory layout works under Wine and Rosetta. D3D12 reported 10.9 GB of video memory available; the attract demo used about 2.3 GB.
- **Race speed** (Tsukuba, 360 Hz physics, autodrive; times from present stamps, since D3DMetal's GPU timestamps are garbage):

  | Render scale | fps | p99 frame | Frames over 33 ms |
  |---|---|---|---|
  | 1 | 101 | 15.8 ms | 1 |
  | 2 | 94 | 17.2 ms | 13 |

  Scale barely matters, so it's CPU-bound: Rosetta translating the game. This is the number a native arm64 build has to beat.
- **Not checked yet:** sound output, controllers, the launcher, longer runs (heat), vsync behaviour.

## Phase 2 result: low memory and the address step (2026-12-19)
Prototype and tests in `tools/macos/guestptr/` (README there has the commands).

**The limit is real.** A native arm64 program on macOS 27 can't map anything below 4 GB: `MAP_FIXED`
there is refused, and linking with a smaller `__PAGEZERO` gets the process killed at launch (exit
137). Raising the program's load address with `-image_base` is ignored: the kernel always loads it
just above 4 GB.

**Design that works:**
- **The window.** Reserve 5 GB anywhere (`mmap`, `PROT_NONE`) and call its 64 KB-aligned start
  `base`. Guest memory goes at `base + PS2 address`: EE RAM at `base + 0x00600000`, the mirrors,
  scratchpad, and the game heap, exactly as the Windows build uses low memory today.
- **The mirror.** `mach_vm_remap` maps the program's own image (code and data) a second time at
  `base + 0xC0000000`. Writes through the mirror land in the real globals, and calls through it run
  the real code. So every global's and function's address fits in 32 bits as an offset.
- **The pass (GuestPtr, an LLVM 23 plugin).** The game is compiled for `arm64_32` (32-bit pointers,
  the EE's struct layout, NEON rather than SSE), cleaned up (`sroa`, `instcombine`, `simplifycfg`),
  then rewritten to `arm64-apple-macosx`:
  - every pointer kept in memory becomes an `i32` guest offset (types map `ptr` to `i32`, so every
    struct keeps its size and field offsets; the pass checks this);
  - loading a pointer gives `base + offset`, and storing one stores `p - base`; `ptrtoint` and
    `inttoptr` convert the same way;
  - a global's or function's address is taken through the mirror; a fixed PS2 address constant
    becomes `base + address`;
  - pointer initialisers in data become link-time constants: `(symbol - image header) + 0xC0000000`;
  - pointers in registers are plain 64-bit host addresses, so calls into host code pass real
    pointers.
  - Pointers are rebuilt with `inttoptr`, not GEPs on `base`. Otherwise LLVM assumes a rebuilt
    pointer can't reach a local, and drops writes (a real bug the test caught).
- **Null.** Two options. `-guestptr-nullbase` makes guest 0 the window's base, so there's no check
  on each pointer load; null constants in game code become `base`, and host functions must treat
  `base` as null at the boundary. The default keeps host null and pays a compare and select per load.
- **Game stacks** must sit inside the window (each game thread gets a stack in it), so a local's
  address fits in 32 bits.

**Results on the M1:**
- **Correctness:** the test program (`ptrtest.c`) gives the 32-bit answers in every variant:
  - structs keep the EE's layout: Node 20 bytes, against 40 when built plainly for 64 bits;
  - PS2 records at 0x00600000 walk correctly;
  - lists, qsort with a game comparator, function and string tables, pointer/integer round trips
    and a local's address kept in a struct all work.
- **Speed**, pointer chasing (`bench.c`), ns per node:

  | Build | Fits in cache | Memory-bound |
  |---|---|---|
  | Plain 64-bit | 1.17 | 6.6 |
  | GuestPtr, pass first | 3.40 | 3.7 |
  | GuestPtr after clean-up | 2.21 | 2.9 |
  | ... plus null as base | **1.80** | **2.5** |

  So the worst case, pure pointer chasing in cache, is about 1.5x slower, and memory-heavy code is
  faster because the structs are half the size. Real game code is mostly float maths and field
  reads.
- **Real game files:** 13 sampled across race, engine, gamedata, startup, media and libstream all
  compiled through the pass, with no problems reported. Code size went up 1-10% on most and 19% on
  one; tiny functions grow more. One needed `instcombine<no-verify-fixpoint>`. These were compiled
  only, not run: running them needs the whole game.

**Still open for phase 3** (in order):
1. **Wire it into `tools/port_build.py`** as a third target next to i686 and x32: build all 30k files
   and link a macOS executable.
2. **SSE:** `recomp_gen*.c`, the VU code and `vumath` use SSE intrinsics. Compile them through
   sse2neon (or SIMDe) on `arm64_32`, and replace MXCSR with FPCR (flush-to-zero, rounding).
3. **Varargs:** game functions that define `...` use arm64_32's `va_arg` layout. Lower them to
   arm64 Darwin's 8-byte slots in the pass, or route them through the host the way
   `scan_variadic` does today.
4. **The host boundary:** host code that hands pointers to the game, or reads game structs that hold
   pointers (`gt4_vu0`, the function table, `gt4_fcall`, kernel and IOP calls) has to convert with
   `base`. List host symbols for the pass, and audit the places Windows today relies on "address =
   pointer".
5. **Code pointers in game data:** `RelocateCodePointers` writes the mirror offset
   (`fn + delta - base`) instead of the host address.
6. **Exactness:** run the physics trace, the George V replay demo and the VU1 checks against
   Windows, bit for bit.
7. **Speed:** keep `base` in a reserved register (`-ffixed-x28`) if the per-function load shows up,
   and look at which hot loops lose the most.

## Phase 3 result: the whole game as native ARM (2026-12-19)
- tools/macos/build_game.py builds every game source on the Mac through the same i686 front end and
  x32 slot rewrite as the 64-bit Windows build (port_build.to_x64), then strips x86 attributes and
  COMDATs, runs GuestPtr and llc to arm64 Mach-O objects. Objects use port_build's names, so
  tools/port_link.py's symbol rules run unchanged on them.
- 30,333 of 30,459 game sources compile (about 16 minutes on the M1, 6 jobs), 0 GuestPtr problems.
  The 126 that fail also fail with the Windows build's own flags (no Windows object either): 93 are
  decomp errors (missing struct members, ambiguous conversions) and 33 hold PS2 MIPS/VU asm. The
  Windows link stubs them the same way, so the Mac game matches the Windows one.
- All 71 runtime files compile (src/game/runtime/gt4_simd.h: NEON-able forms under GT4_MACOS, SSE2 on
  Windows; unimplemented.c writes through host calls on the Mac).
- tools/macos/link_game.py: port_link's stubs, function table and redirections (ld64 -alias_list),
  then a link check of all 30,298 kept objects. Nothing game-side is missing: the only undefined
  symbols are the 191 host functions (gt4_*, plus gt4port_cross_min_out_frames) that the Mac host
  layer has to provide (build/game/macos/host_needs.txt on the Mac).
- Not done yet: game code pointers in data still need the mirror's offset at load
  (RelocateCodePointers), guest memory and thread stacks inside the window, and exactness checks;
  all need a running host, so they move into phase 4.

## Phase 4 scope (host layer)
- src/hal + src/host: 61 files, about 68,000 lines (plus 8,700 renderer lines); 42 use Windows APIs
  (threads/events, timers, files, XInput/DirectInput, WASAPI, D3D12, sockets).
- Order: a headless host first (guest memory window + mirror, kernel threads, files, timers, the 191
  host calls), boot to the first game frame with no picture, compare against a Windows trace; then
  SDL3 window/input/audio; then the SDL3 GPU renderer (phase 5).

## Phase 4 progress: headless boot (2026-12-19)
- The Mac program links (host + game, 0 undefined) and starts: guest window mapped, data placed, CD server up,
  SDK, C runtime and library initialisers run, and game `main` (0x00107F08) starts.
- Windows reference: `t_macref` (hidden, `GT4_HEADLESS=1 GT4_RUN_SECONDS=40`) reaches the memory-card
  ConfirmDialog after ~5 s, 229 log lines. The Mac run has to match it.
- Host fixes: every guest address cast goes through `hal::Ptr` (identity on Windows); guest code pointers
  (32-bit mirror offsets) are called through `hal::Ptr` too (kernel handlers, alarms, SIF callbacks, thread entry,
  `Call()`); packed `%s` keeps 0 as null; x86-only code (GT4_RCX jump patches, stack scan) is off on the Mac.
- Address-step (GuestPtr) fixes found by booting:
  - global/function addresses are `base + 0xC0000000 + (G - image start)`, not `G + delta`: code reached through
    a game function pointer runs in the mirror, where `G + delta` added the offset twice;
  - pointer parameters arriving below 4 GB (an int in one decomp file's prototype, a pointer in another's) are
    rebased on entry; with null-is-base, 0 is rebased too;
  - calls into the host turn the game's null (the base) into a real null and a returned null into the base;
  - struct results: AArch64 passes the hidden pointer in x8, the PS2 and x86-64 as the first argument; decomp
    callers pass it as a plain first argument, so game code drops `sret` and both sides use x0.
- Class tables (`__ZTV…`) the link reports missing are added to `abs_syms.txt` by `tools/macos/add_vtables.py`
  (the game's vtable - 8, as tools/port_link.py does).
- Crash reports on the Mac go straight to stderr: pc/lr as image offsets (mirror folded back), x0-x3, and the
  return addresses left on the stack (`atos -o gt4pc -l 0x100000000 <0x100000000 + offset>`).

## Phase 4: headless boot matches Windows (2026-12-20)
The Mac build boots headless to the memory-card dialog (LoadRoot 4.19 s, CheckRoot, ConfirmDialog), in every run,
with totals within 1% of the Windows reference over 40 s (2397 vsyncs, 49,906 DMA transfers, 844,583 GS
primitives; Windows 2397 / 49,538 / 838,247). What it took, in order:
- **Faster builds: `tools/macos/build_wsl.sh`.** The game and runtime objects are built in WSL (LLVM 23.1.7 release
  tarball in `~/llvm23`, the tree in `/root/gt4mac`), only objects newer than the last send go to the Mac, and the
  Mac links. A pass-only rebuild is ~3 min (the M1 took ~8), the full flow ~5 min, a few files ~20-40 s.
  `build_game.py` keeps each object's pre-pass IR (`.pre.bc`), so a pass change reruns only the pass and codegen.
- **setjmp/longjmp.** AArch64 can't lower `llvm.eh.sjlj.*`: `for_arm` rewrites them to `gt4_setjmp`/`gt4_longjmp`
  on a full-size jmp_buf the host keeps per game buffer (`gt4_jmpbuf`, src/hal/game.cpp).
- **Label addresses** (`&&label`, the Adhoc interpreter's hThread::execute0) and every other code/data address
  go through `inMirror` (raw < base ? raw + delta : raw): llc mixed absolute and PC-relative forms.
- **Pointer results and parameters** that arrive as 32-bit offsets are rebased, zero- or sign-extended alike.
- **Everything below 2 GB.** Game code treats addresses as signed ints, so the low heap (0x40000000), thread
  stacks (0x58000000) and image mirror (0x60000000) now sit below 0x80000000, as on Windows.
- **Stub-only system names** (bzero, ...) stay the system's: the back end writes calls to them itself.
- **No alignment promises.** Clang marks C++ `this`/references `align 8`; the optimiser folded the 32-bit mask
  into `& 0xFFFFFFF8` and a 4-aligned GT4.VOL result was copied 4 bytes low (every file open failed with 9).
  The pass drops `align` on pointer parameters, results and `!align` loads.
- **Host calls by real address, found by `callee()`.** `getCalledFunction()` is null when the call's type differs
  from the declaration's (the x64 rewrites leave such calls), so some runtime calls to host functions stayed
  direct `bl`s and ran the host function from the mirror, where its statics are mirror copies. That was the
  random module-load stall (lost wake-ups, a stuck log mutex).
- **`GT4_GUARD_HOST=<host_pages.txt>`** maps the mirror's host-only data pages read-only (the list comes from the
  link map, `link_mac.py host_pages`), so a game write into host data faults where it happens. It caught the
  last bug on the first try.
- Debug prints in game files: a `dbghex` helper calling `gt4_tty`, rebuilt with
  `build_game.py --force --frontend --only <name>` in WSL; restore the file from `D:\GT4\build\game\src` after.
- Still to do: window, input, sound (SDL3, phase 5), the renderer (phase 6). Nothing here is committed.

## Phase 5: SDL3 window, sound and controllers (2026-12-20)
- `src/platform/macos/sdl_host.cpp` (new) replaces the window, sound and PlayStation-pad stand-ins:
  - **Window:** an SDL3 window (Metal renderer, Retina pixels: 2560x1374 on the Air), events pumped on the main thread.
    Keys go to the Win32 stand-in's key table as Windows virtual-key codes, so `iop_pad.cpp` reads the keyboard as on
    Windows. Alt+Enter or Cmd+Ctrl+F toggles fullscreen. Nothing is drawn yet (phase 6), so the window is black.
  - **Sound:** an SDL3 audio stream pulls the SPU2 mix at 48 kHz. The device opens on its own thread while the mix
    runs on the clock, then the device callback takes over (never both). `GT4_AUDIO_DEVICE=<name part>` picks an output.
    The bench Mac's default output is Jump Desktop's virtual device, which takes 5 to 40+ s to open: the game stays
    responsive and silent, logs a warning at 5 s, and plays once it opens.
  - **Controllers:** SDL3 gamepads. Xbox-style pads answer `XInputGetState`/`SetState` (the Mac's `LoadLibraryW`
    hands `iop_pad.cpp` a stand-in XInput module); DualShock 4 / DualSense answer `PsPadRead`, and the DualSense's
    trigger effects use the same report bytes (`pspad::Build`, now shared: `ps_pad.cpp`'s HID reader is Windows-only)
    through `SDL_SendGamepadEffect`. Rumble through `SDL_RumbleGamepad`.
- **IPU register pages:** Windows protects the IPU's four 4 KB register pages and emulates each access (`IpuTrap`);
  the Mac had no trap, so the movie player's channel-4 start went to plain memory and the intro movie hung (and its
  sound with it). The Mac's 16 KB pages can't protect just those, so the GuestPtr step now turns every load and store
  based on a fixed address in 0x10002000 / 0x10007000 / 0x1000B000 / 0x1000E000 (variable offsets too: `IPU_IN[i]`)
  into `gt4_ipu_rd` / `gt4_ipu_wr` calls. The intro movie now plays: by 10 s 98,801 DMA transfers vs Windows' 96,731.
- `tools/macos/run_gui.sh SECS VAR=VALUE...`: runs `mac1/gt4pc` in the logged-in desktop session (a launchd gui job;
  plain SSH can't open a window). It deletes the old binary before copying: copying over a signed binary in place
  keeps the kernel's cached signature and the new one is killed at once (exit 137).
- Checks: the same `GT4_INPUT` route (movie, TopRoot, GameRoot, CategoryRoot, CourseRoot, MakerRoot) reaches the same
  pages at the same times on both builds. The first sound effect is identical to Windows (RMS 1477 vs 1473, peak 9741).
- Test-card lesson: compare against Windows on the same card (`GT4_MEMCARD`): the Windows exe's default card is the
  user's real one next to the exe (it has a save: intro movie), an empty card shows the create-save dialog instead.
- Not tested: a real controller, the DualSense triggers or rumble on the Mac, and keys typed into the window (nobody at
  the Mac). Wheels stay stubbed.

## Phase 6: the renderer on SDL3 GPU (Metal) (2026-12-20)
The Direct3D 12 renderer runs unchanged on the Mac through a D3D12 stand-in on SDL3 GPU
(`src/platform/macos/d3d12_sdl.cpp`): command lists are recorded and replayed as SDL passes at `ExecuteCommandLists`,
upload heaps are staged into one transfer buffer per list, constant buffers become uniform pushes, and `D3DCompile`
turns the HLSL into SPIR-V (glslang) and then Metal (SPIRV-Cross).
- **Works and matches Windows:** the title, High Speed Ring and Deep Forest races (side by side with a hidden Windows run:
  same positions, speeds, cars, sky, HUD), and the menus: Arcade, Single Race, course select with its preview movie, car
  makers, the Ford dealer, the car colour page and its 3D car. Every draw is done (`GT4_SDL_STATS=1`: 0 dropped).
- **Speed:** 60 pictures a second in races at render scale 2, about 1.2 cores and 800 MB. vsync off still gives 60: the
  Mac presenter has no in-between pictures yet (`PacedNs`/`KeepPicture` are stubs), so that is full speed for now.
- **Fixes this phase:**
  - **Binding collision (the black 3D):** glslang gives `b2`, `t2` and `s2` the same binding, so remapping textures and
    samplers overwrote constant buffer S2's slot (native shapes' constants). Constant buffers now map from 1000+register,
    samplers from 2000+register before the remap.
  - **Depth-only pipelines** (depth-first) have no pixel shader; Metal needs one: an empty `nothingps`.
  - **Stack arguments (GuestPtr):** Apple's arm64 ABI packs stack arguments at their natural size, so a pointer or small
    int past the 8th register argument lined up differently between recompiled int callers and pointer callees
    (func_00420AA8's 12th argument). The step now passes those as i32 on both sides.
  - **Struct-return pointers** are rebased like other pointer arguments (RacePS2Base__render_cars), and every non-host
    call's pointer result is rebased (CourseData__getRunway is declared to return int).
  - **Small things:** textures at least 1x1, a 1x1 shader-panel picture, constant blocks past a buffer's end padded with
    zeros, Metal shaders compiled with relaxed maths and no contraction (`GT4_SDL_FPMODE`, `GT4_SDL_FPCONTRACT`;
    `GT4_SDL_FASTMATH=1`: as SDL has it), texel reads bounds-checked on request (`GT4_SDL_BOUND=1`), new render and depth
    targets cleared to 0 as D3D12 hands them out (`GT4_SDL_NOZERO=1`: not), vsync off = immediate or mailbox present.
- **Texture rows (the striped popup boxes, fixed):** SDL's Metal copy takes a texture upload's rows as packed (the
  region's width) whatever `pixels_per_row` says, while D3D's rows sit `RowPitch` apart (256-byte aligned). Every texture
  under 64 texels wide came out with every other row empty and only its top half used: the Driving Options popup's
  dropdown boxes, its difficulty bar and the cursor hand. Uploads and readbacks whose rows are not packed now go one row
  at a time. Found by reading the bar texture back from the GPU (`GT4_SDL_BINDLOG=WxH` with `GT4_SDL_BINDLOG_FROM=<s>`:
  the bindings and constants of draws whose t0 is WxH, and t0's texels to `gpudump_WxH.rgba`); `GT4_TEX_DUMP=<tbp>`
  writes the CPU-decoded textures to compare (`GT4_TEX_WORKERS=0` so they are decoded there).
- **Rain speed (wet Tsukuba, render scale 2, lap timer at 30 s; Windows 16.8 s):** safe maths ran the race at half speed
  (8.7 s); relaxed maths 14.5 s; fast maths with no pragmas and no bounds checks 16.3 s; render scale 1 16.5 s. The other
  pragma mixes all land at 14.3-15.0 s, within the noise of single runs on the fanless Air, which slows as it heats over
  back-to-back runs. Default: relaxed, no contraction. A proper in-run frame-time measure is still to do.
- Also checked: Motegi (dusk sun) and wet Tsukuba (spray, wet road) render as on Windows; the race HUD matches.
- Not done: Windows relinked only for the debug switch (no Windows race check this phase), in-between pictures, MSAA,
  the launcher (phase 7).
- Also noted: the GS CSR updates use `volatile long*` with `_InterlockedOr/And` (gs.cpp, kernel.cpp): on the Mac `long`
  is 8 bytes, so they touch 0x12001004 too. Harmless today (atomic, upper half unused) but should be `int32_t`.

## Launcher and package (2026-12-20)
- The Photino launcher runs on macOS (WKWebView): `Platform.Mac`, pages on `gt4://launcher/` as on Linux, `open` for
  folders/files/links, `osascript` alerts before a window, the native `gt4pc` (no .exe) started directly, display sizes
  from `system_profiler`. The page gets `body.mac`: Spec II, Triple, VR, Wheel, HDR, ray-traced shadows, Discord and
  Older renderer are hidden. Updates point at the Mac zip (no patch install).
- Publish on Windows: `dotnet publish launcher/GT4Launcher -c Release -r osx-arm64 --self-contained true -o <dir>`
  (Photino.Native.dylib is universal); then on the Mac `tools/macos/make_mac.sh OUT GAME LAUNCHER_DIR REPO VERSION`:
  the folder `GT4-ReGPU-Mac` (gt4pc, lib/ with SDL3, glslang and SPIRV-Tools from Homebrew re-pointed at
  `@executable_path/lib` and `@loader_path`, fonts, docs, README-MAC.md, version.txt) and `GT4 ReGPU.app` (the launcher,
  icon from assets/icon.png), all signed ad hoc, zipped with ditto: 42 MB.
- The player's files stay beside gt4pc, outside the app. An app run from a quarantined download is translocated, so the
  launcher says to clear the quarantine (`xattr -dr com.apple.quarantine`), as README-MAC.md does.
- Tested on the M1 from a fresh unzip: the page loads with the Mac tabs, Play starts the game from the bundled libraries
  and it boots into the intro movie. Test hooks: `GT4_LAUNCHER_TAB="play&selftest"` writes what the page shows to
  launcher.log and presses Play; `GT4_LAUNCHER_TRACE=1` logs the page files served. (No screenshots: the SSH session
  has no screen-recording permission.)
- Not checked by eye: the launcher's look on the Mac, file dialogs (disc picker), the other tabs' buttons.

## Race speed pass (2026-12-20)
Tsukuba, 6 cars, autodriven, vsync off, MacBook Air M1 (fanless: back-to-back runs vary by 10-20 % as it heats).

| Render scale | Before | After | CrossOver (Wine) |
|---|---|---|---|
| 1 | ~77 | ~125-135 | 101 |
| 2 | ~74 | ~90-117 | 94 |
| native (4 on the Air's 2560-pixel window) | ~55, 60 cap | ~95-101 | not measured |

What it was, in d3d12_sdl.cpp and sdl_host.cpp (Mac-only files):
- **60 fps cap:** `PresenterPicturesPerFrame` answered 1 on the Mac, so uncapped races (360 Hz physics, vsync off) held one picture a step. It now answers as Windows does: 0 with vsync off, else the display's refresh over 60.
- **Render passes:** the renderer binds an alpha "sink" as RT1 for draws that write no alpha, so RT1 swapped between the sink and the alpha-byte target draw by draw. Each swap was a new Metal render pass, which on Apple's tiled GPU stores and reloads every target: ~160 passes a picture. A draw whose PSO writes nothing to a slot, and does not sample the open pass's texture there, now keeps the open pass (`KeepSlots`). ~160 -> ~68 passes.
- **Clears:** full clears are left pending and become the load op of the next pass on that target (flushed before a copy or a draw samples it, and at the list's end). -12 passes a picture.
- **Redundant binds:** samplers, storage buffers, vertex and index buffers, and the pipeline lookup are skipped when they repeat the open pass's (each bind made SDL's Metal backend set them again at the next draw).
- **Uploads:** one cycling transfer buffer instead of a new one per list (a driver allocation every picture).
- Switches to compare: `GT4_SDL_KEEP=0`, `GT4_SDL_DEFER_CLEARS=0`, `GT4_SDL_REBIND=1`.

Measuring: `GT4_SDL_PERF=1` logs every 5 s presents a second, draws, passes, replay/record/wait times per picture and the audio mixer's share; `GT4_SDL_PASSLOG=n` logs each pass and copy of the n-th present. `GT4_PROF=1`'s freewait line says whether the game waits on the renderer.

Left, at native scale: the GPU (swapchain waits 5-10 ms a picture). ~28 render passes a picture are split by GPU copies of the target (draws that read their own target); each split stores and reloads the targets. Not tried: replaying lists on a thread of their own (SDL wants the swapchain acquired on the main thread).

## Perf pass 2 (2026-12-20): what the 60 Hz Air actually shows
- The Air's screen is 60 Hz and macOS composites every window, so presents above 60 are never seen. The Mac now caps
  pictures a step at the display's refresh over 60 even with vsync off (`PresenterPicturesPerFrame`, sdl_host.cpp;
  `GT4_MAC_UNCAPPED=1` = the old way). Races: a steady 60 instead of 70-100 uneven presents.
- Car select at native scale (4, 2816x2160 targets) fell to 13-14 fps: a frame takes the 7-core GPU ~17-19 ms, and
  merged frames (gs.cpp FinishBuilding, up to 4) draw every frame in them, so the merges grew to 4 and stayed (56 frames
  drawn a second, 14 shown). On macOS, menu frames (VBLANK closes, not race pictures, not readback syncs) no longer
  merge: the GS waits for the renderer. Car select at native scale: 52-60 shown a second. `GT4_MERGE_MENU=n` /
  `GT4_MERGE_MOST=n` (all platforms, default 4) are A/B knobs. Races still merge (real time).
- Passes opened for a draw that writes nothing to slot 1 bind the target last drawn as that colour target's partner
  (`g_partner`) instead of the renderer's sink, so the next alpha-writing draw keeps the pass: car select 54 -> 46
  passes a picture, GPU 14.4 -> 13.4 ms at scale 3, pictures identical. `GT4_SDL_PARTNER=0` off.
- Measuring: `GT4_SDL_GPUTIME=1` (with GT4_SDL_PERF) waits for each list, logging GPU ms a present; perf also logs
  vertices, pipeline switches, pass attachment MB loaded/stored, unused depth/second targets; GT4_SDL_PASSLOG adds each
  pass's draw count, written slots, depth use and sampled targets.
- Dead ends: building pipelines in the background at creation (guessed keys missed, draws waited on the lock: worse);
  skipping repeated full-screen copies in the car select (their constants differ: each copies another part of the car).
- Race start: a 100-130 ms stall per new pipeline the first time ever (Metal compiles; its own cache makes later runs
  ~10 ms in all), plus one ~260 ms pause while the race loads.

## Perf pass 3 (2026-12-20): big grids, night races, judder
- **Grids above 8 cars never finished loading on the Mac** (12- and 16-car races sat on the loading screen): the early
  gt4.ini read that sizes guest RAM, the heap (48 MB) and the display lists (1.5 MB) for a bigger grid looked for the
  folder's last `\` only, found none in a Mac path and read the program file instead, so a 16-car race ran in the
  6-car memory. memory.cpp GridCarsEarly now takes the last `\` or `/`. Checked: 12 and 16 cars race on the Mac; the
  Windows race check passes.
- **16-car night race at native scale (Route 5 Club)**: 60 fps in most places, 32-43 where many lamps are in view.
  There every lamp's flare test (GT4's own: patch, copy to a 64x64 scratch, reductions, 1x1 sprite read back) costs
  4-5 passes, up to ~110 passes a picture; GPU ~19.5 ms against ~10 elsewhere. At render scale 2 the same stretch holds
  60 (GPU 7-13 ms). Measured and ruled out as the cost: attachment loads (DONT_CARE on the 1280x3584 target: no change),
  rect-clear passes (skipping them: no change), SDL render area, frames in flight. ~7 passes a picture into a
  1280x3584 target (x4, y8 samples a GS pixel) take ~1 ms each in draws (fill), the largest single item.
- **Judder is display timing, not frame rate.** The Mac now writes GT4_FRAMELOG (tools/framelog.py's csv) too, VBLANK
  frames included, with `closed` = when the GS thread closed the frame (GsFrame::closedAt). In a 6-car Tsukuba race at
  scale 2: frames close 2.5 ms (median) to 9 ms after their VBLANK (the game's own work), the renderer takes 5.8 ms,
  the GPU ~9.4. With vsync off (IMMEDIATE) that spread puts ~15-19% of pictures a refresh early or late on a 60 Hz
  screen (modelled: shown at the first refresh after the GPU finished); with vsync on (FIFO) ~0.1%. No thread is
  saturated (busiest ~35% of a core), and the event pump takes 0.06 ms. **Recommendation: vsync on for the Mac** (the
  default; the test package's gt4.ini had it off).
- Real on-screen times: an SDL built with the test hook `SDL_GT4_Presented` (drawable presentedTime) fills the csv's
  last column. They read 0 while the Mac's screen is locked: macOS shows nothing then. To be measured with the screen
  unlocked.
- New debug switches (d3d12_sdl.cpp): `GT4_SDL_PASSLOG=<n>` or `=<t>s` (from the first present t seconds in),
  `GT4_SDL_PASSLOG_N=<count>`, `GT4_SDL_DRAWLOG=1` (each draw's count, scissor, viewport, shader), copy passes tagged
  with their cause, whole-resource copies logged; `GT4_SDL_PASSTIME=1` (each pass waited on: per-pass GPU ms, with a
  ~0.3 ms floor); `GT4_SDL_INFLIGHT=n`; `GT4_SDL_GAPLOG=t`.

## Perf pass 4 (2026-12-20): FPS counter, vsync latency
- **FPS counter** (all platforms): `perf_overlay = true` in gt4.ini, the launcher's "FPS counter" switch,
  `GT4_PERF_OVERLAY=1`, or F8 in the game (fn+F8 on a Mac keyboard). Frames a second, average and worst frame time,
  the 1% low and a graph of the last 240 frame times (lines at 60 and 30), over the top middle of the window: GT4's
  race HUD leaves that clear. host/perf_overlay.cpp draws it with its own 5x7 pixel font (no GDI), the renderer copies
  it on like the shader panel. `GT4_PERF_OVERLAY_PNG=file@t` writes the panel t seconds in (a test aid).
- **Real on-screen times** (SDL test hook, Mac screen unlocked), Tsukuba 6 cars, scale 2:
  - vsync off: 5-6% of pictures shown a refresh early or late (judder), ~15 ms pad-to-screen.
  - vsync on: 0.1%, but **~150 ms** from pad to screen. The race load left a backlog that never drained: a capped
    race's frames close at VBLANK like menu frames, so the menu rule (no merges) held them too, and producer and
    screen run at the same 60. Now a race may merge to drain a backlog in its first 6 s (or 6 s after a pause),
    while the renderer keeps up (56+ presents a second) and the waiting frame is over two refreshes late
    (gs.cpp; `RaceRunningFor` in iop_pad.cpp). Vsync on: **~55 ms**, every picture on its own refresh.
  - Merging whenever the renderer kept up cost the 16-car night race at native ~15% (merged frames draw twice):
    tested and dropped. `GT4_MAC_RACE_NOMERGE=1` = never merge races (A/B).
  - `GT4_SDL_DRAWABLES=2` (CAMetalLayer maximumDrawableCount, objc runtime from d3d12_sdl.cpp): another ~8 ms off
    with vsync on, but double buffering halves the rate when the GPU misses a refresh, so it stays opt-in.
- presentedTime reads 0 while the Mac's screen is locked: check `ioreg -n Root -d1 -a | grep -A1 IOConsoleLocked`.

## Perf pass 5: present thread (2026-12-20)
- Uncapped races stopped near 112 fps at every render scale. `SDL_WaitAndAcquireGPUSwapchainTexture` spent
  ~5.3 ms a picture in `[CAMetalLayer nextDrawable]` (SDL's own fence wait was 0), which only returns once the
  GPU has finished the frame before; the GPU idled while the render thread replayed the next frame, so the
  two took turns (8.9 ms = ~3.5 CPU + ~5.3 GPU). Found with timers added to a test SDL build.
- Fix (`d3d12_sdl.cpp`, `pt::`): in races with vsync off, the picture is copied into one of three textures
  on the frame's queue and a present thread waits for the drawable and blits the newest copy (an older copy
  not yet drawn is dropped). Menus present on the render thread as before (after `pt::Drain`).
  `GT4_SDL_PRESENT_THREAD=0` turns it off, `=1` forces it everywhere, vsync on is unchanged.
- Tsukuba, 6 cars, uncapped: scale 1 114 -> 237 fps, scale 2 111 -> 219, native 112 -> 114 (GPU-bound there).
- Night race (Route 5 Club, 16 cars, native, normal 60 cap), fps per 5 s: before 65/56/59/33/43/49/59/61,
  now 69/59/53/39/58/64/59/61. Showroom native unchanged (~58-60).
- Not checked on screen: the Mac was locked, so these count pictures sent, not shown.

## Perf pass 6: rect clears and self-read copies (2026-12-20)
- Native race: GPU ~8.3 ms a picture (~120 fps uncapped). Not shader maths (FASTMATH/FPCONTRACT no change).
- Rect clears (a rectangle of a full-size target) each took a pass of their own: a whole load and store for a
  small clear, 9 of 27 passes in a native race picture. Now drawn in the open pass when it has the target, or
  left pending and drawn at the start of the next pass that has it (`LayoutClearPipe`, `clearps4`; integer
  formats and rects outside the pass's area go in their own pass as before). GT4_SDL_FOLD_RECTS=0: off.
  29 -> 21 passes a picture, attachment traffic -20%, native race +2-3% (121 -> 123 fps).
- Night races: ~70 lamp tests a picture each read their own target as a texture (selfTex), and the renderer
  copied all of it and its alpha bytes for each (2816x2748 at native: several GB a picture). gs_renderer.cpp
  now copies only the box the run's UVs cover (clamped or well inside, no region repeat; GT4_SELFTEX_BOX=0:
  whole). Shared with Windows (race check passes, night flares match). Route 5 Club, 16 cars, native, 60 cap:
  worst 5 s stretches 38-42 -> 48-58 fps, 50 ms+ gaps there 17-34 -> 0-10. Lamp readbacks the game sees:
  mean 193-197 old vs 186-209 new over two runs each (run-to-run noise), similar hidden/visible shares.
- Next: each lamp test still splits the render pass (a copy between draws on the same target).
- Races with vsync off are now uncapped by default (sdl_host.cpp PresenterPicturesPerFrame: RaceRunning()); menus
  keep the screen's limit (the showroom's in-betweens). GT4_MAC_UNCAPPED=1 lifts it everywhere, =0 keeps it in races.

## Frame pacing check on screen (2026-12-20 evening)
Measured what reached the screen (test SDL's presented hook, Laguna, 6 cars, scale 2, screen unlocked):

| Mode | Refreshes that repeated a frame | that skipped one | Pad to screen |
|---|---|---|---|
| Uncapped races (d3f3279) | 30% | 21% | ~1 s (GPU queue) |
| Uncapped + GPU reports | 16% | 15% | ~47 ms |
| Capped to 60 (now the default) | 7-9% | 7-8% | ~15 ms |
| Vsync on | 0.1% | 0.1% | ~85 ms |

- Uncapped races are capped again (sdl_host.cpp; GT4_MAC_UNCAPPED=1 still lifts it). On a 60 Hz panel the extra
  pictures only showed as uneven motion, and a flat-out GPU made the fanless Air miss game steps as it heated.
- PresenterGpuPending/Bound/Busy now report the GPU's real load (sdl_presenter.cpp, a fence-waiting thread), as on
  Windows: they were 0, so nothing held the game back from queueing a second of pictures. GT4_MAC_GPU_REPORTS=0: off.
- Vsync on's ~85 ms is structural, not a backlog (no merges happen): one refresh each for the game's hand-over, the
  render thread and the screen, plus two drawables waiting. Fewer drawables (GT4_SDL_DRAWABLES=2) or frames in flight
  only moved the wait upstream. Cutting it needs the game to start each frame later (just-in-time pacing).
- The showroom's 25 ms+ gaps at native (~110 in 30 s) are the same with every switch of the day off: the GPU limit.

## Just-in-time pacing: the screen lock (2026-12-20 night)
The game's VBLANK clock ran free at 59.94 Hz at whatever phase it started, against the screen's 60. Now (sdl_host.cpp
PresenterClockNudgeNs, kernel.cpp timer thread) a CVDisplayLink gives the screen's refresh times and each VBLANK nudges
the clock (at most 0.5 ms) toward a set point of the refresh. GT4_MAC_JIT=0: off; GT4_MAC_JIT_LOG=1: a status line
every 5 s; GT4_MAC_JIT_AT=ms: a fixed set point.
- Vsync off: the set point puts each picture's ready time (VBLANK to GPU done, measured: ~13-15 ms at scale 2) ~6 ms
  after a refresh. Laguna, on screen: set point sweep 0.5/-3/-6/-9/-12 ms gave 17.5/8.9/0.4/0.6/12.7% of refreshes
  repeating a frame; repeats of the adaptive point 2.5-7% against 7-9.5% unlocked (runs vary; frame time spread, ready
  p99 ~22 ms, is the floor). Pad to screen unchanged (~15 ms).
- Vsync on: 2 drawables (a third only held a queue), the VBLANK 8 ms before a refresh, and a queue in front of the
  screen (pictures ready over two refreshes after their VBLANK for 1 s) drained by holding the clock back a refresh
  (the lock rests meanwhile, or it pulls straight back). Laguna: pad to screen 85 -> 65 ms median, repeats 0.2%.
  A drain shows one picture twice. Floor: the render thread waits a refresh for the drawable shown before.
- Showroom unchanged (lock on/off the same). The sweep of vsync-on set points was cut short by the screen locking.

## Up to date with 0.9.10 and Rygar Edition (2026-12-22)
- `origin/main` 8e2e63f merged into the Mac line (branch macos-update). Physics is identical to Windows over 1,460 frames.
- Vertex uploads: main binds the whole vertex buffer (52 MB) once and draws from offsets. Views over 256 KB now upload
  only what the draws read (`kBigView`, d3d12_sdl.cpp): 52 MB to 0.8 MB a picture.
- Rygar's weather: SDL3 GPU binds storage buffers from their start only and has no typed buffers. Views that start
  partway in are copied to side buffers before the draw's pass (`MakeSides`), and envlight_hlsl.h reads its small numbers
  packed under `GT4_SDL_BUFFERS`. Texture registers of 16 and up are packed into the 16 slots.
- The Mac's shader cache has a magic of its own (gs_renderer.cpp `kCacheMagic`): change it with `ShaderHeader`.
- `SUCCEEDED`/`FAILED` test the low 32 bits: `long` is 64 bits here, so `D3DCompile`'s error passed as a success.
- Speed, uncapped at native scale: Tsukuba about 59 fps (76 before the merge); about 2 ms a picture of it is the wheel
  blur (report 93), whose 20 small passes a car split the scene's pass. The night race's full pictures are level; the
  showroom's about 4 ms slower (the car reflections' second pass is 1 ms of it).
- Comparing builds: 5 s averages mix in cheap loading frames. Take GT4_FRAMELOG and compare full pictures only.

## Pipelines ahead of the draws, and the pink camera cut (2026-12-23)
- **Precompile.** The renderer's precompile made only its pipeline states; Metal's pipelines also need the targets' formats,
  so each was compiled at its first draw. `ahead` (d3d12_sdl.cpp) writes down each one drawn with in `gt4_pipelines.cache`
  and makes them behind the precompile screen, on threads. `pipeline_seed.inl` and `pso_seed.inl` hold the ones our test
  runs drew with, for the first start: after renderer changes that add pipelines, play a few races and run
  `tools/macos/pipeline_seed.py FOLDER` on the caches they leave.
- Measured cold (`GT4_SDL_COLD=word`: macOS's own shader cache has none of them), Tsukuba, native scale: 61 draws waited
  over 5 ms, 3.4 s in all, before; none after. The precompile screen: 1.9 s before, 5.3 s at a first start, 2.8 s at the next.
- `GT4_SDL_AHEAD=0`: off (A/B). `GT4_PIPELINE_CACHE_FILE`: another place. The shader cache's magic is GMS4.
- **Pink picture at the camera cut.** The fade reads the old picture's R, G and B from the alpha bytes of three buffers. The
  green one is new then, and grows as it is filled; targets' views were read at the replay, not as the command was recorded,
  so what was drawn before it grew was lost (`ViewNow`). Any target that grew mid-picture had this.

## Perf pass 8 (2026-12-23): frames behind, reflection pictures, light tests
- **Races began 2-3 s behind the pad at native scale.** The first pictures after a load are slow, the game went on, and
  the GS queue (32 MB) held seconds of frames; the drain then merged four frames at a time (~60 ms gaps for ten seconds).
  kernel.cpp: the VBLANK clock stands still while 3 or more VBLANK frames wait to be drawn (`GT4_MAC_BACKLOG`, 0: never;
  `GT4_MAC_BACKLOG_LOG=1`). Counted from GsEndFrame to after BackClose (`GsVblanksBehind`). Tsukuba, 6 cars: lag 2198 ->
  ~100 ms at the start, ~25 ms after 3 s; gaps over 50 ms in the first 9 s 31 -> 1. Night race, 16 cars: 2-3 s -> 0.1-0.27 s.
  When the GPU cannot keep 60 the race runs slower than real time with it on or off (full queue before, held clock now).
- **The cars' reflection pictures** (256x256, FBW 4) had two lines to a column: ten of 1280x3584 a picture, ~2 ms each at
  night. Now square samples (`SquareGrid`, `GT4_SQUARE_GRID=0`: as before). The biggest saving of this pass.
- **Light tests** (LampOrder, passes.inl): the scene's alpha patches of lamps that don't overlap go together
  (`GT4_LAMP_ORDER=0`). 70 tests still take ~31 rounds (far lamps lie on each other): ~5%.
- 16-car night race, native, vsync off, all off -> on: 17.6-27.5 fps -> 23.5-34.6 fps after the start; GPU 41.0/35.5/30.3 ->
  31.3/27.7/21.0 ms a picture.
- `GT4_SDL_PASSSPLIT=n` (with PASSLOG, PASSTIME): a logged pass ends every n draws, to find the dear ones.
- Left: the camera cut's fade (three full-screen channel passes, ~17 ms a picture for ~30 pictures).
- race_check's attract half can fail falsely: GT4 plays one of two edits of the Paris demo, one with tinted, very dark shots.

## Perf pass 9 (2026-12-23): the base race
- **The fence's lock was the biggest cost.** `Fence::Poll` waited for the GPU with its mutex held, and the thread that waits
  for each picture (`GpuThread`) sits in it all the time. The drawing thread (`PresenterFenceDone`) and the game's pacing
  (`PresenterGpuPending`), asking only whether a picture was done, stood still until the GPU had finished it, so processor and
  GPU took turns. `sample` showed it: 160 of the drawing thread's 810 samples in `__psynch_mutexwait`. It waits unlocked now
  (`GT4_SDL_FENCE_HOLD=1`: as before).
- **`GT4_SDL_GPUTIME=1` hid that**: with it on, a picture's 9.5 ms on the GPU looked like the whole limit. Compare its figure
  with the real time between pictures before calling a race GPU bound.
- **On/off inside one run** (`src/host/ab_test.h`): `GT4_AB=NAME` with `GT4_SDL_GPUTIME=1` turns a switch over every 16
  pictures and logs the difference in GPU time, good to about 0.04 ms in 14 s. Whole runs differ by 1 ms and more.

| Switch (0 turns it off) | What it does | GPU ms a picture, Tsukuba, native |
|---|---|---|
| `GT4_PS_MERGE` (now 0 on the Mac) | each kind of plain draw has its own shader | -0.41 |
| `GT4_SHINE_FIRST` | the glare's picture goes before the scene; the glare reads the scene in the open pass | -0.16 |
| `GT4_SDL_CLEAR_IN_PASS` | a whole clear of a target in the open pass is drawn there | -0.16 |
| `GT4_SDL_KEEP_NODEPTH` | a draw that uses no depths keeps the open pass | -0.03 (within the noise) |
| `GT4_SDL_CLEAR_PAIRS` | colours and alpha bytes cleared together stay a pair | none measured |
| `GT4_SDL_BACK_RING` | three back buffers in turn, no copy for the present thread | about 1 fps |

- A Tsukuba picture is 10 passes, from 15; the scene is one pass, from three.
- Checked and left alone: `GT4_DEPTH_FIRST` saves 0.09, `GT4_REFLECT_ONCE` costs 0.13 (it fixes doubled reflections).
- What is left: the drawing thread is busy about half the time and the GPU needs about 9.5 ms, so the GPU is the limit again
  at native scale. The study's larger ideas (glare, curves and HUD in the scene's own pass) are the next step.
- Results, native, uncapped, pass 8's build -> this one: Tsukuba, 6 cars, 60-64 -> 81-101 fps; 16-car night race 32-43 -> 52-59 fps
  after the start. At 2x and the 60 cap both hold 60; pictures finish a little less evenly (spread 3.8 -> 4.7 ms).
- The shipped pipeline list has 281 entries (181 before): a cold start's loading screen takes 6.7 s (5.3), no draw waits.

## Own reflections (2026-12-23): night races
- At night GT4 draws each car's reflection (surroundings copied over 256x256, then lamps added) into one buffer just before
  that car, so the scene was left and taken up again for every car. `OwnReflections` (`renderer/passes.inl`) moves these
  pictures to before the scene, each in a target of its own (its number in FRAME's bits 9-15 and in fbTex's bits 16+); the last
  stays in GT4's buffer. It stops at anything it does not expect and leaves the rest as it came (`GT4_DROP_LOG=1` says why).
- Each picture is sized by its car on the screen (`OwnPicture`, `GT4_OWN_SIZES=0`: all full size; `GT4_OWN_TEXELS`, 2 by default).
- `GT4_OWN_REFLECT=0` turns it off; on by default on the Mac only.
- **Most of the saving is the size, not the passes**: 16 cars, Route 5 clubman, native: -5.8 ms a picture (21.0 -> 14.9),
  of which the sizes alone -4.2 in a separate run. 6 cars, full Route 5: -1.2 (+-0.5).
- Uncapped fps after the start, 16 cars at night, native: 43-59 -> 65-78 (two runs), lag 81-186 -> 52-66 ms.
- Route 5 (full) falls to 47-50 fps at ~20 s with both builds: not looked into.
- Hong Kong (dusk) and day courses have no such pictures: unchanged.

## Where the next frames are (2026-12-23, measured with the own-reflections build)
- At 2x, capped, everything tried holds 60: Tsukuba and Route 5 (6 cars), Route 5 clubman (16 and 32 cars, night), showroom.
- At native, capped, only the start of a night race under the trackside camera falls short (46-54 fps), and the showroom (~54).
- **The Route 5 dip is largely the wheel blur**: two chains of 11 passes, each reading itself through copies. Leaving them out saves
  up to 3.5 ms (+-0.5) of ~20 there, 1.9 over the whole run. The lamp tests' ceiling is only 0.4-1.0 (+-0.3-0.9).
- Checked and small: Z copy boxed to the glows 0.1-0.3 (night), the final draw dropped 0.3-0.4, hardware bilinear ~0.2 (not exact).
- Checked and turned down: an automatic scale (0.5-3 ms only while behind, may hitch), curves in place as first described.
- The first pass in a PASSTIME log also holds the wait for the previous picture: leave it out.

## The wheels' blur in its own pictures (2026-12-23)
- `OwnWheels` (passes.inl), `WheelPicture`/`WheelBegin` (gs_renderer.cpp); `GT4_OWN_WHEELS` (on everywhere since 2026-12-27),
  `GT4_WHEELS_FIRST=0` leaves it where GT4 draws it.
- GT4 (func_00453BB0) blurs the player's wheels in one 64 x 192 buffer that reads itself: 11 passes and ~33 copies a wheel, in
  the middle of the scene, each over the buffer's whole target (2816 x 2748 where a bigger picture had been drawn there).
  Now the stretched picture and the rim are two pictures of 64 x 192, two passes a step, no copies, before the scene; only
  the last rim goes into GT4's buffer.
- Two targets of the buffer's own size were not enough (-0.3 +- 0.3 ms): the big target was loaded and stored each step.
- Checked by drawing the same wheels both ways in one picture: inside the wheel at most 3/255 apart, on under 0.001% of the
  pixels. The picture's last lines, outside the wheel, differ (GT4's way at a high render scale leaves a stray dark line
  there): the turned copy's corners read a few lines past the rim, which here are one step old (`kPast`).
- Route 5, 6 cars, native: -1.2 +- 0.4 ms over the run, about -2 at the trackside start. No change where GT4 draws no blur
  (it does so only while the car is large on the screen: not from the chase view).

## The showroom at native scale, and GT Mode's crash (2026-12-23)
- **Where the time went.** GT4 draws the showroom car four times, each a fraction of a pixel aside, and averages them: 18 to 19 ms
  a picture on the M1 at native scale (16.7 is needed). By leaving parts out: the car's own draws 5.8 ms (samples 2 to 4), the
  background copies 4.3, the averaging 2.3, the shadows 1.4.
- **CarBox** (`passes.inl`, `GT4_CAR_BOX`, on everywhere since 2026-12-27): from the second sample on, the background and the averaging are
  drawn only where the car and its shadow are. Elsewhere the four samples are equal, and so is their average. 19.8 -> 16.0 ms;
  capped, 51-54 -> 60 fps, with 0-1 gaps over 25 ms in 5 s instead of 6-12. Drawn both ways in one picture at four angles:
  every pixel of both buffers equal, alpha too.
- **The dealers' and used car showrooms** draw the car's reflection as well, averaged of two, and do some work for nothing: two
  backgrounds painted over before they are seen, and the average copied out and back over itself, twice. CarBox drops those
  too: 20.9 -> under 16.7 ms; capped, 50-54 -> 60 fps. The whole picture drawn both ways, three times each in the Arcade and
  a dealer's showroom: the display, S and A equal in every pixel.
- **Tried and dropped:** the shadows before the background and the first sample straight into the average (16 -> 11 passes,
  1.5 -> 0.8 GB loaded a picture) saved 0.2 ms: pixels shaded are the cost there, not the passes.
- **GT Mode crashed as it opened**, on every Mac build so far (the test routes had only been Arcade Mode and races).
  `func_0021A760` gives back its one s64 argument, which arrives as two 32-bit halves; the caller passes a pointer, so the upper
  half is whatever the register held. Windows uses the low 32 bits of a pointer; the Mac's address step took the whole for a
  host pointer. Now in `GuestPtr.cpp`: a pointer argument or result outside 2^32..2^47 (macOS has no addresses above) is a guest
  offset, by its low half; and for the six functions of that kind the low half is always taken.
  Physics after it: 1,460 frames equal to Windows but for heap pointers (all 384 apart). Checked on the Mac: map, Home, garage,
  a dealer, used cars, quitting to the title and back, licence test B-1. (Buying, events and saving: the next section.)
- Button routes there: from the title `17:down,18.5:cross`; map at ~22 s; `25:up` Italy, then `27.5:right` used cars, `24:down`
  the licences; crosses 6 s or more apart. The scripted mouse (`@`) does nothing on the Mac.

## Up to date with main 0.10.1 (2026-12-23)
- `origin/main` 33a5814a (0.10.1: the Auction, redrawn gauges, the modern controller layout) merged without a conflict.
- **A merge that brings host functions the game calls needs `tools/macos/host_syms.txt` made again** (the names of
  `port_link.host_names()`, plus the hand-kept `gt4_jmpbuf`): a name missing there links and seems to work, but the call runs
  the mirror's copy of the host's code, with its own idea of locks. Four were missing this time; `build_wsl.sh` checks it now. The steps: `bash tools/rebuild.sh`
  (Windows; it also makes `build/game/src` again), the list, `GT4_SYNC_GAME=1 GT4_MAC=... bash tools/macos/build_wsl.sh`.
- The version comes from `CMakeLists.txt` now (`build_host.py`), and a change of it compiles the files that use it again.
- `make_mac.sh` packs `assets/courses` (Championship Builder). The arrow over the game hides after 2 s at rest, as on Windows.
- **Finishing any race, event or licence crashed** (every Mac build so far): recompiled code can build a PS2 code address
  itself (`ResultArcade__getStrobeActionCallback` at 0x3DF950 returns 0x3DF390; 68 functions do), which the load-time
  relocation never sees. Windows' exception handler sends such a call on to the native function; `CrashSignal` (main.cpp)
  does now too, and logs `game: PS2 code pointer 0x... called from ...` once per address. This also makes
  `GT4_SPEED_PC=3DF390` (the finish line as a time mark) work on the Mac.
- **Gran Turismo Mode tried on the Mac:** a used car bought, saved and there after a restart; Sunday Cup raced to its results
  and replay; licence B-1 to its result and Retry; Driving Park; with Z-tune on: the Auction (bids, a win, the car kept), the
  Championship Builder with its photos into a first race, the Open arc gauge, R2/Cross/Square as the modern layout has them.
  Not tried: tuning, selling a car, prize cars, wheels.
- Test routes (scale 2, a card with a car opens on the map at ~16 s): Beginner Events `17:down,19.5:right,22:cross`; the Auction
  `17:up,19:right,21:right,24:cross`; the Builder `17:up,19:right,20.7:up*0.1,23:cross`. `GT4_VSPEC=1` turns Z-tune on (off by
  default: 1,042 table edits in the log are there either way).

## Releasing the Mac version (2026-12-23)
- **The zip:** `GT4_MAC=user@host bash tools/macos/release_mac.sh` on the release's own commit, after `tools/rebuild.sh`
  and before `installer/build-release.ps1`, which adds it to `SHA256SUMS.txt`. The version is CMakeLists.txt's. It clears
  the Mac's source copies, compiles the game in WSL and the host on the Mac, and stops if a source that compiles on
  Windows didn't for the Mac (`check_game.py`), if a library needs a macOS newer than 14 (`make_mac.sh`), or if a home
  folder's path is left in the package. The Mac must be awake; its game with debug notes stays in `~/gt4release`.
- **Every release needs one,** hotfixes too: a Mac launcher offers a release only when it has a `GT4-ReGPU-Mac-*.zip`.
- **Libraries:** Homebrew's only run on the macOS they were installed on or newer (27 here), so SDL3, glslang and
  SPIRV-Cross are built from source for macOS 14 (`build_deps.sh`). .NET 10 asks for 14 too. Everything the program takes
  from the system's C++ library is in macOS 13.3, checked against an older SDK, but it has only been run on macOS 27.
- **Updates:** the launcher's Updates tab (`Updater.cs`, ApplyMac) replaces files one by one, swaps the app whole, and
  writes `version.txt` last. A folder dragged over the old one in Finder would delete the memory cards.
- **Not signed by Apple:** the player clears the quarantine once (`README-MAC.md`). `gt4pc` and the app are signed ad hoc.
- **Licences:** `licences/` holds the texts of what is built in; `make_mac.sh` adds the libraries' own.
- **Test before publishing:** unpack the zip in a new folder, start it with no `gt4.ini`, race to the results, open Gran
  Turismo Mode, and update a copy of an older folder that has a save (`GT4Launcher --apply <zip>`).

## The launcher's cap decides (2026-12-24)
- Races with VSync off were held to the screen's rate whatever `max_fps` said (`PresenterPicturesPerFrame`, sdl_host.cpp). They now
  run to `max_fps`, or with no limit at 0; 60 is one picture a step on the screen lock, as before. VSync on: the refresh, or the
  cap if lower. Menus keep to the refresh. `GT4_MAC_UNCAPPED=0` brings the old limit back for a test, `=1` frees the menus too.
- On screen (60 Hz Air, scale 2, 6 cars; refreshes with no new picture / motion off even, 95th percentile / picture's moment to
  the screen). Tsukuba, 19 s each: VSync 0.2% / 0.5 ms / 65 ms; 60: 4.1% / 12 / 16; 120: 3.5% / 9 / 27; 240 (182 fps): 1.0% / 9 / 30;
  no cap (246 fps): 0.4% / 8 / 33. Laguna, 87 s each: 60: 7.4% / 14 / 19; 120 (115 fps): 5.4% / 10 / 27; no cap (177 fps): 1.5% / 11 / 34.
  So no cap is no choppier than 60, with ~15 ms more lag (pictures between two steps need the later step first, as on Windows),
  and VSync on is much the smoothest. No cap elsewhere: Route 5 club with 16 cars 125 fps, native Tsukuba 135, native Route 5 club 92.
- One uncapped Laguna run of 150 s had the GPU stop for 158-260 ms three times, and a 45 s run at 120 once for 83 ms; three runs of 100 s after
  (60, 120, no cap) had none. Not explained.
- The frame log's screen times were wrong above the refresh: pictures a newer one overtakes are never sent, so the count ran on.
  `ShownAs` (d3d12_sdl.cpp) tells which were.

## 0.10.2 and its new launcher (2026-12-24)
- Main d1b65211 merged. The page is 0.10.2's; the Mac's parts are classes on it: `not-mac` (pages and rows the Mac hasn't
  got), `mac-only` (FPS counter), `win-only`. `usable()` in shell.js reads the classes, so a hidden page has no group either.
  `macWords()` puts the texts in a Mac's words. tests/launcher/page.mjs runs the page as a Mac too.
- The disc search looks only where macOS asks nothing (not Desktop, Documents, Downloads or other drives).
- The garage's picture (Garage.cs) runs the game with GT4_HIDDEN=1: sdl_host.cpp makes a hidden window (no Dock icon, the
  front app stays in front, the full size asked for) and sdl_presenter.cpp makes the pictures without presenting them.
  `GT4Launcher --garage` makes one from Terminal; GT4_GARAGE_KEEP=<folder> keeps the game's whole pages.
- Checked from the finished 0.10.2 zip on the Mac: all 28 launcher pages and the first start in the real window, the garage
  (5 s), menu music, updating a 0.10.1 folder, Tsukuba to the results and replay, Route 5 Clubman at 60, GT Mode, Play.
  Physics: 1,460 frames equal to Windows but for heap pointers. Not by hand: sound in the game, controllers.
- A game started by a launchd job dies with the job: test Play with `open -n "GT4 ReGPU.app" --args --play`.

## 0.10.7 (2026-12-25)
- Main c7a7bed3 merged: 0.10.3 to 0.10.7 (menu frame rate, threaded car physics, frames prepared ahead, lettering uploaded on its
  own thread, modern computer drivers, Rygar Edition's skies and shadows). From here a Mac version goes out with every Windows one,
  from the same commit and with the same number.
- **The stand-in for D3D12 now has two queues in use at once.** Main's `ArtUpload` (texture_upload.inl) submits from its own thread. The
  staging buffer was shared, both threads let the old one go, and a 16-car night race crashed as it loaded ("pointer being freed was not
  allocated" under `ExecuteCommandLists`). A copy queue now has a staging buffer for each list and its own last submit, which its
  fences wait for. Anything else a copy list comes to use must not be shared with the drawing thread's either.
- **Host functions the game calls take real pointers** where the game passes one: in a register a game pointer is a host address, and
  the window is only 64 KB aligned, so its low half isn't the game's address. `gt4_cars_run`, `gt4_item_near`. Pointers read
  from game memory are still 4 bytes (`hal::Ptr`).
- New for the Mac: presenter functions main added (`PresenterRetire`, `PresenterFenceWait`, `PresenterRacePic` and others), 19 names in
  `host_syms.txt`; stubs for the GPU warmer (Windows only) and Wine's Discord relay. The stall log keeps its loop times only.
- The launcher asks `ps` for a process's arguments, so it knows its own hidden games there too (0.10.6's fix for a grey update button).
- **Rygar Edition's sun shadows needed four things the stand-in hadn't:** comparison samplers, drawing into and clearing one layer of a depth
  array, a blank array while there is no map yet, and a slot each for the two textures glslang makes of one that is read both with and
  without comparing (Metal: "cannot reserve 'texture' resource location"). Sun, rain at night and snow now look as on Windows (Tsukuba).
- **The alpha byte was read from the wrong target** in every Mac build before this one: `dstFetch` has no register, so 0, and SPIRV-Cross
  gave it t0's place, so the variant for target 1 read target 0's red. It goes by its number now, as the one-number type Metal wants there.
- A shader that Metal refuses leaves its text beside the program (`failed_<name>.metal`): SDL doesn't pass on Metal's message, a few
  lines of Swift with `makeLibrary(source:)` do. `GT4_SDL_REGLOG=1` logs the texture registers of each shader as it is translated.
- **The shader cache holds translated text,** so a change of the translation needs a new mark: `GMS5` (d3d12_sdl.cpp and gs_renderer.cpp).
- Rygar's lamps draw every pixel here (no D24S8 on Apple GPUs: `envlight: ... every pixel`), as on Windows cards that can't.
- Speed against 0.10.2, twelve rotated runs (native, Tsukuba, 6 cars): the same within 1%, with 1, 2 or 3 physics threads.
- Discord status works (a stand-in socket: connected, then the course and car).
- **0.10.8** (the launcher's fix for a patch unpacked into its own folder) came in on top. It never triggers here (the app has no
  `launcher` folder), but the version has to match. `release_mac.sh` stamps the launcher with the version, as `build-release.ps1` does.

## Full-screen stutter (2026-12-25, after 0.10.8)
- **Full screen needs three drawables.** With VSync on, the screen lock had set two, measured only in a window. In full screen macOS hands
  the pictures to the screen itself, and with two each came back only every second refresh, for seconds at a time and with nothing to
  draw: 451 and 516 pictures over 25 ms in runs of 24 and 14 s at Tsukuba (2x), 24 and 23 with three (14 s each), 3 with VSync off. A
  window is fine with two (5 and 8). `DrawablesFor` (d3d12_sdl.cpp) looks with every present, so it follows full screen as it comes and
  goes, and starts at three when full screen is asked for. `GT4_SDL_DRAWABLES=2` or `3` fixes the number.
- **New drawing surfaces are cleared together,** before the next lists run (`zeroing`): each had a command buffer of its own, and a race's
  first pictures make some 120. Target work in those pictures, six pairs without a window: 13.6 ms on average before, 2.9 after.
  `GT4_SDL_ZERO_EACH=1`: as it was.
- **Threads that ask for less than normal priority get it** (`SetThreadPriority`: QoS utility), and the ones that draw the dials, the course
  map and the lettering ask (`hal::BackgroundThread`, nothing on Windows). `GT4_MAC_BACKGROUND=0`: as it was.
- The log says what the drawing thread did in each gap over 25 ms (the first 200), its processor time included.
- **Measuring full screen:** only with nobody at the Mac. A game behind another window waits up to a second for each drawable and its
  pictures get no screen times; count those (the csv's last column) before believing a run. `GT4_FULLSCREEN_EVERY=s` goes in and out.
