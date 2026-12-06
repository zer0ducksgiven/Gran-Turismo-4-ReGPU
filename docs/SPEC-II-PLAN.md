# Spec II support: research findings and plan (draft, 2026-12-05)

> **Update 2026-12-06:** Stage 1 is done. See [SPEC-II-SPIKE.md](SPEC-II-SPIKE.md). Both gates passed. Spec II ships no CORE: its game is a plain ELF equal to the beta's code plus an 11.5 KB start-up hook. 34% of retail code is identical in the beta and 16% differs only in offsets. Some section 1 guesses below are superseded by the spike.

Gran Turismo 4 Spec II v1.10 (https://www.theadmiester.co.uk/specii/) is a fan mod. It ships as one xdelta patch (689 MB) that turns the **GT4 Online Public Beta** disc (NTSC-U, SCUS-97436, MD5 `3306538778dda2ded87ceaf52c944a98`) into a 3.68 GB Spec II disc (MD5 `2c89bc11ccf68dc68f8af39c9e75096a`). Our port is built for retail SCUS-97328 v1.01 only. This document covers:
- what we learned;
- the route we recommend;
- the order of work.

## 1. What we know

### The mod

- It changes the **engine (ELF), the scripts and the data**.
- Engine changes:
  - The FAQ says "Spec II changes the disc image and executable".
  - Its game CRC changed at v1.06 and again at v1.09.
  - Settings like the GT3-style chase cam, 480p by default, trigger scaling, assist overrides and the Quick Menu live in the executable.
- GT Mode logic is Adhoc script. The published source (OpenAdhoc-GT4SpecII, GPL-3) covers:
  - gtmode, arcade, option, setting, boot and the `quick-*` race projects;
  - a `specii/` folder of data modules: event-win car unlocks, typical opponents, Event Synthesizer courses, discounts, achievements, drivetrain swaps.
  - All of it compiles to **Adhoc bytecode version 7**. Retail GT4 is version 5; our VM has exactly the 37 v5 opcodes.
- Content is new data: cars (including Korea-only models), engine sounds for 400+ cars, physics fixes, new events, Circuit Valencia, and new UI art. It is not in the source repo, only on the patched disc.
- Saves:
  - The FAQ says retail GT4 saves do not work with GT4 Online or Spec II.
  - Beta saves do work.
  - Spec II keeps its own settings in an extra memory-card file (`Config_SpecII`) through the network-config API.
- Online and LAN play are disabled in Spec II. We can stub the network stack.
- Emulator requirements: there are no special PCSX2 settings and no extra RAM; it is a normal 32 MB game.

### The patch, decoded (our own decoder, `tools/xdelta_decode.py`, every window checked)

- xdelta3 with DJW secondary compression, 440 windows. The source named in the header is "Gran Turismo 4 Online Public Beta.iso".
- **71% of the output (2.63 GB) is the beta disc copied byte for byte**, moved 1350 sectors earlier.
- The rest:
  - the first ~437 sectors, which hold the disc's UDF/ISO9660 file system, are rewritten;
  - **one ~516 KB file is patched in place** (output offset 0xE388000);
  - **1.05 GB of new data is appended** at the end: compressed payloads, `ADCH` script headers, and Spec II UI and credit strings.
- About 2.3 MB at the start of the beta (sectors ~652-1786) is dropped and not reused. This is probably the old executable or CORE, but it is unconfirmed.
- The file list can't be read without the beta disc, because the file-system records are copied from it.

### The Online Public Beta

- It was built on 2006-05-30 (build 76), more than a year after retail (build 415). It uses Adhoc v7 and its own car database (`GT4_PREMIUM_US2560`).
- It is **not binary-compatible** with retail.
  - A Spec II modder's addresses for the brake-heat code are in `third_party/gt4-decomp/knowledge/race-car-sound.md`:

    | | Spec II | retail | shift |
    |---|---|---|---|
    | code | 0x2B2AF8 | 0x3F3A68 | -0x140F70 |
    | static table | 0x663800 | 0x622330 | +0x414D0 |
    | runtime table | 0x73F6E8 | 0x845A10 | -0x106328 |
    | car-object field | +0x524 | +0x504 | +0x20 |

  - Code, data and bss moved by different amounts, and the car struct grew. So the beta is a different build of the same code base, not retail moved to new addresses.
- gt4-decomp covers retail only. No decompilation or symbol map of the beta exists anywhere we could find.
- `src/disc/core_gt4.cpp` notes that the GT4 Online CORE may be **encrypted**. Nobody has checked this yet.

### Our port

- Everything is keyed to retail addresses:
  - 1,151 override files (758 named `func_<addr>`, 2,867 distinct addresses used);
  - about 1,535 functions recompiled from retail MIPS (`build/core/ram.bin`);
  - `adhoc_methods.txt` (2,463 natives);
  - `RelocateCodePointers`, the data window, `kEeHugeFloats`;
  - the VU1 translation of one fixed microcode image.
- **There is no runtime check of which build is on the disc.** `hal::LoadGame` would place a beta CORE's data over retail code and run, corrupting state silently.
- These carry over to another build unchanged:
  - renderer, presenter, audio, pad and wheel, settings, launcher;
  - the CD/DVD sector server, which serves any ISO;
  - all the tooling (import, build, link, gen_recomp, vu1_translate, the check scripts).

## 2. The policy problem (this decides the route)

Two statements from the mod's side apply directly to how this port is built:

1. **Spec II FAQ, "Can I use Spec II as a base for my own mods?"** (update 2026-09-28): permission now covers only projects "clearly majority human-designed and human-made". The author does "not condone and will never support a mod that was created by simply pointing an LLM at the Adhoc repo".
2. **Nenkai/OpenAdhoc** (the upstream of Spec II's scripts) has an `AGENTS.md`, "AI / LLM Use Is Not Permitted". It forbids AI tools from reading, analysing or deriving output from that repo. GTAdhocToolchain, PDTools and GT4FS may carry the same notice; we have not checked.

Disclosure: during this research, agents had already cloned and read the Spec II fork (which has no `AGENTS.md`) and fetched upstream's README and `AGENTS.md` before either policy surfaced. Those copies are deleted, and nothing in the plan below uses them.

**What follows from this:**
- **Do not port Spec II's scripts or data onto our retail engine.** That would rebuild the mod from its source with AI, which is what the author has asked people not to do. It is also the weaker route technically: it has to cover v7 to v5, beta-only natives, the +0x20 struct growth, and different database schemas, all on top of retail physics.
- **Do run the user's own unmodified Spec II disc, the way PCSX2 does.**
  - The user supplies the beta disc and the mod's own xdelta.
  - Our work is engine compatibility with the Online Beta build, derived from the user's own discs and our own tools. It does not touch the mod's source or Nenkai's repos.
  - Nothing of Spec II is copied, rebuilt or redistributed.
- **Before shipping anything, the user should contact TheAdmiester** (and ideally Nenkai) and describe the project honestly. Supporting Spec II without the author's blessing on a "popular mod we have to support" would backfire.

## 3. Recommended route: an Online Beta build of the port

The port gets a **second executable, `gt4pc-online.exe`**. It is the same host, renderer, audio and launcher, with game code for SCUS-97436. A Spec II disc runs on it unmodified, as do the plain beta and later Spec II versions, as long as the executable layout stays on the beta's.

Why this route:
- **Fidelity:** GT Mode behaves exactly as Spec II, because it is Spec II's own scripts, data and ELF changes running.
- **No dependence on the mod's source.**
- **The retail port stays untouched.**

What it costs: this is the largest job since the original port. The beta needs its own game code, so its functions must be matched or recompiled, and the overrides re-pointed.

How the game code is derived (consistent with "no emulation"):
1. **Match by bytes.** Every beta function whose MIPS is identical to a retail function, with relocations and addresses masked, reuses the retail decomp C. This applies only where the struct offsets it touches are also unchanged. The struct audit is part of the match, not an afterthought.
2. **Recompile the rest** with `tools/gen_recomp.py` against a beta `ram.bin`. It is the same instruction-level MIPS-to-C we already use for 1,535 retail functions. The hand-tuned signature tables (`FSIG`, `JALR_SIG`, `passthrough_skip.txt`) have to be redone for the beta.
3. **Fork the override tree** for the beta: `src/game/override_online/`, addresses remapped through the step-1 function match. Overrides whose function changed are re-derived by hand. Do not turn every retail override into an address macro; refactor shared code only once both builds run.
4. **The Adhoc v7 VM comes with the beta's own code.** The 60 `override/adhoc` files are redone against it.

## 4. Work plan

### Stage 0: inputs and safety (now; small)

- [ ] The beta ISO arrives (`C:\Users\scott\Downloads`, downloading). Verify MD5 `3306538778dda2ded87ceaf52c944a98`.
- [ ] Policy:
  - The user contacts TheAdmiester.
  - Agents stay off the Spec II and Nenkai repos and tools; we write our own readers from the formats seen on our own discs.
- [ ] Add a **CORE hash gate in `hal::LoadGame`**: an unknown build stops with a clear message instead of silent corruption. This is cheap and useful now.
- [ ] Disk space:
  - D: has 9.3 GB free and C: has 16.4 GB.
  - The beta (2.65 GB) and the patched Spec II disc (3.68 GB) together need about 6.4 GB.
  - Keep the patched disc on D:. During analysis, extract only the file list, GT4.VOL entries and CORE.

### Stage 1: measurement spike (about 1-2 weeks; decides everything)

Each step answers one open question.

| # | Step | Answers |
|---|---|---|
| 1 | Apply the xdelta to the beta with our own decoder (`tools/xdelta_decode.py` already decodes every window; it needs an apply mode). Check the output MD5 is `2c89bc11...`. | We get a real Spec II disc |
| 2 | List the ISO trees and the GT4.VOL TOCs of retail, beta and Spec II with `src/disc/iso9660.cpp` and a VOL reader of our own. Diff entry by entry. Identify the 516 KB island, the dropped 2.3 MB and the appended files. | Where the ELF and CORE live; which files Spec II changes |
| 3 | Open the beta CORE: plain deflate like retail, or encrypted? | **Gate G1**: if we can't open it, no faithful route exists. Stop and report. |
| 4 | Build `elf_diff.py`: masked-byte function hashes and call-graph anchors, retail vs beta vs Spec II. Report three counts: (a) all functions; (b) the Adhoc VM; (c) the natives GT Mode uses (car data, garage, race setup, events, memory card, network config). Also measure the struct-offset drift. | **Gate G2**: the size of the job |
| 5 | Diff the VU1/VU0 microcode images, the IOP modules and the GS/render back end against retail. | How much of the renderer path is reused as is |
| 6 | Write our own `.adc` header reader and disassembler from bytes on our discs. Use it for a v7 opcode histogram and a census of the natives the scripts call (compared with retail's 2,463). | Which VM and native work the beta build needs |
| 7 | Compare the beta's save layout (memory-card files, the `BASCUS-97436...` folder) with retail's. | Save handling and the launcher's save tab |
| 8 | **PCSX2 reference:** run Spec II in our PCSX2 harness (`pcsx2_drive.py`, `pcsx2_pine.py`). Capture boot, GT Mode home, dealer, event hall, a race, results and a save. | The oracle for every later milestone |

Exit:
- A short report with the real numbers.
- A re-estimate of Stage 2 from those numbers.
- A go/no-go decision with the user.

### Stage 2: the Online Beta build (estimate after Stage 1; expect months, not weeks)

| Milestone | Done when |
|---|---|
| M1 Second decomp project | `project.toml`, loader, `symbol_addrs`, `functions.csv` for SCUS-97436. Function match and recompile coverage = 100% of reachable code. |
| M2 Links and places data | `gt4pc-online.exe` links. `LoadGame` and `RelocateCodePointers` use beta tables. Data window, `kEeHugeFloats` and gt4_functable are rebuilt. |
| M3 Boots | Title screen and menus with real data, from the plain beta disc first and then Spec II. Network and DNAS are stubbed. |
| M4 GT Mode loop | Buy a car, tune it, enter an event, race, win a prize, save, reload. This includes the `Config_SpecII` extra save. Results match the PCSX2 reference (screens, prices, garage, event completion). |
| M5 Race parity | Physics, AI and sound checked with `race_check` and `phys_trace` against PCSX2. Spec II's own physics and sound data must behave identically. |
| M6 Port features | Re-point, in order of value: render scale and clarity, widescreen and ultrawide (Spec II already has real widescreen), 360 Hz physics, uncapped races, wheel and force feedback, look camera, chase camera. The retail-side hooks are the template. |

### Stage 3: launcher and installer ("Spec II" profile)

- The user picks the beta ISO and the Spec II zip. The launcher:
  - checks both MD5s;
  - applies the xdelta locally;
  - verifies the output MD5;
  - launches `gt4pc-online.exe`.
  - Nothing from the mod or the disc is shipped.
- **Pin supported versions by output MD5** (v1.10 first). Unknown versions get a clear "not yet supported" message, because Spec II releases often and has changed its executable twice.
- Separate save folder. Importing an existing PCSX2 Spec II memory card is a first-day feature for existing players.

## 5. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| The beta CORE is encrypted and we can't decode it | Route blocked | Gate G1 in week 1, before any other investment |
| Few functions match retail | Mostly recompiled code; the bug classes that cost months on retail (x87 leaks, float argument order, VU branch rules) come back at scale | Gate G2; reuse every checker in `tools/check_*.py`; PCSX2 state-slot bisection |
| The author objects | Can't ship | Ask before building past Stage 1 |
| Two executables to maintain | Every new feature costs twice | Shared host and HAL; fork overrides first, merge common code later |
| Spec II updates move code | A new version breaks | Pin by MD5; the beta layout is fixed, and the mod's ELF patches are small |
| Disk space | Analysis stalls | Stream xdelta output; delete intermediates |

## 6. Rejected: port Spec II onto the retail engine

- It needs a v7 VM or v7-to-v5 transcoding, beta-only natives, adapters for the +0x20 car struct, and converted car, sound and engine databases.
- Spec II's physics edits would then run on retail physics, so fidelity would be approximate.
- Beyond that, it means rebuilding the mod from its source with AI, which the author explicitly does not support (section 2).
- It is kept only as background. It is not a fallback.
