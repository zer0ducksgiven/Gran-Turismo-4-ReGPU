# GT4 PC port: handover (12 Nov 2026)

## What this is
A native PC port of Gran Turismo 4 (SCUS-97328 v1.01) built from the gt4-decomp decompilation:
the game's own code compiled for 32-bit x86 with clang, a D3D12 renderer, native replacements
where the decomp has no source. No emulation. PCSX2 is the visual parity reference only.

## Where it stands
- Boots, runs menus, loads an Arcade race at Nürburgring, runs the race loop, draws the HUD.
- The 3D world is black (VU1 programs `3D50` and `3EA0` have no translated code; more gaps likely).
- The race simulation is frozen (frames 54 game-seconds apart are byte-identical).
- No sound. Movies decode but slowly.
- 30,126 of 30,244 decomp sources compile; 148 link stubs; 34 unresolved symbols.
- Visual status page: `docs/reports/gt4pc-status.html`.

## Git
- One commit: `3b7d2d3` on `master`. No remote. Everything after it is uncommitted (see below).
- Ignored: `build/`, the ISO, `third_party/gt4-decomp/`, `tools/llvm/`, `ref_src/`, run output
  (`frame_*.png`, `port_arc*/`, `ref_pcsx2/`).

## Build and run
- Build: `bash tools/rebuild.sh [--recomp] [--full]` (17 s to 2 min). It stops on any failed stage.
- Race route: from PowerShell,
  `Start-Process cmd -ArgumentList "/c D:\GT4\tools\route_arcade.cmd 4"`.
  Output goes to `port_arc4/gt4.log` and `port_arc4/frame_<t>.png`. About 40 s of wall time.
- Original MIPS code: `py -3 tools/dis.py ADDR` (hex, no `0x`). Native address to function:
  `py -3 tools/addr2func.py ADDR`.
- There is one build directory, so only one agent may change and build the main tree at a time.
- More detail and the known bug classes are in the memory note `gt4-build-loop`.

## The owner's rules for this phase
1. Do not modernise the game's C logic.
2. Never guess a PS2 hardware address. Cite ps2tek, ps2sdk or PCSX2 for every one.
3. Fixed-width 32-bit types for guest pointers and guest-visible fields, so a 64-bit build
   cannot corrupt addresses.
4. Struct byte offsets must match the original MIPS disassembly exactly.
5. Isolate the hardware, do not rewrite it: route SDK calls, MIPS asm blocks and register pokes
   into clean boundary functions before touching gameplay logic.
6. Lowest level first: vector units (VU0, VU1) with unit tests, using GLM for the reference math.
7. No blind changes: every change is followed by a build and a test, then verified.
8. Use Sonnet for spawned agents (token cost).

## References (local, in `ref_src/`, git-ignored)
`ps2sdk/`, `pcsx2/` (VU semantics: `pcsx2/VUops.cpp`, `VUflags.cpp`), `glm/` (1.0.1),
`ps2tek/ps2tek.html`.

## Swarm 1 (running): map the codebase and build the foundations
- Workflow run `wf_c56fa91c-7b8`. Script:
  `C:\Users\scott\.claude\projects\D--GT4\da9b5805-348a-4d18-bb14-3e7c977cb4ba\workflows\scripts\gt4-swarm-1-map-and-foundations-wf_c56fa91c-7b8.js`
- To resume after a stop: `Workflow({scriptPath: <that file>, resumeFromRunId: "wf_c56fa91c-7b8"})`.
  Finished agents return from cache. Per-agent results are in `journal.jsonl` in
  `...\subagents\workflows\wf_c56fa91c-7b8\`.
- It was stopped once and relaunched with every unfinished agent on Sonnet. Builders were told to
  continue from the partial files already on disk and to re-check them.
- Eight read-only mappers: VU1, VU0, 3D render path, GS accuracy, frozen simulation (the only one
  allowed to launch the game), performance, code structure, ABI debt.
- Seven builders, each limited to its own new files, each followed by an independent verifier and
  a repair pass:

| Deliverable | Files |
|---|---|
| VU float ops and flags | `src/vumath/vu_float.h`, `tests/vumath/test_vu_float.cpp`, `build_float.sh` |
| VU divide, convert, EFU | `src/vumath/vu_divconv.h`, `tests/vumath/test_vu_divconv.cpp`, `build_divconv.sh` |
| VU integer, memory, branch timing | `src/vumath/vu_intctrl.h`, `tests/vumath/test_vu_intctrl.cpp`, `build_intctrl.sh` |
| Struct-offset checker | `tools/check_struct_offsets.py`, `docs/audit/struct_offsets.md` |
| Hardware register table | `src/hal/ps2_hw.h`, `tools/check_hw_addresses.py`, `docs/audit/hw_addresses.md` |
| 64-bit safety | `src/hal/guest_types.h`, `tools/check_64bit.py`, `docs/audit/host64.md` |
| Hardware isolation inventory | `tools/check_hw_isolation.py`, `docs/audit/hw_isolation.md` (+ `.json`) |

- None of these is included by the main build yet. Treat them as unverified until the verifier
  results are read.
- The VU reference takes its expected values from PCSX2's interpreter and ps2tek, with citations.
  ps2sdk has no captured hardware register values, so none are claimed.
- The last agent writes `docs/SWARM-PLAN.md`: the ordered, serial plan for the main tree.

### Results already in (two mappers finished before the stop)
**Performance**
- No stray debug probes on hot paths; logging is about 34 lines per second.
- The real costs are structural: the DMA device thread never blocks and pins a core; VU1 code is
  scalar with per-instruction flag bookkeeping that is mostly dead; the GS back end takes a mutex
  per register write and uploads non-32-bit textures pixel by pixel; every kernel call takes a
  global recursive lock; the renderer never evicts textures.

**Structure**
- Overrides (747 files) bypass every import transform, so they miss later fixes; 55 already do.
- 73 overrides are byte-identical to what the import produces now and 33 are large preprocessed
  dumps kept for a one-line change. About 120 are hand-written.
- No `TEMP` probes remain; there are 26 scattered `GT4_*` environment flags instead.
- Game-side natives poke hardware registers directly in 6 runtime files and 3 overrides, and 23
  imported decomp sources still use raw hardware addresses.
- Three PS2 functions have two native definitions in different runtime files.

## Swarm 2 (next): serial fixes in the main tree
Start it when `docs/SWARM-PLAN.md` exists and the verifier results have been read.
- One Sonnet agent at a time, in plan order, lowest level first.
- Each step: make one change, run `bash tools/rebuild.sh`, run the unit tests and the race route,
  check the named log line or frame, then an independent verifier confirms before the next step.
- Run `tools/check_struct_offsets.py` on every function a step touches.
- Commit after each verified step so a bad step can be reverted.

## Uncommitted right now
`.gitignore` (adds `/ref_src/`), `docs/HANDOVER.md`, and the swarm 1 deliverables listed above.

## Other sessions
The earlier "GT4 boot crash chase" session (`local_21e315e7-c5d0-4526-b8a2-d8e14b1bf8a8`) was
stopped mid-turn. Its work up to the race HUD is in the first commit.
