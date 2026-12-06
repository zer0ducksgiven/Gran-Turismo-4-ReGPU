# Spec II Stage 1 spike: results (2026-12-06)

This is the measurement spike from [SPEC-II-PLAN.md](SPEC-II-PLAN.md) section 4, Stage 1.

**Verdict: go.**
- **Gate G1 (can we get at the code?): passed.**
- **Gate G2 (how much carries over from retail?): passed with caveats.**
- An adversarial check re-ran every number marked verified below.

Ground rules:
- All work used only the user's own discs and tools we wrote.
- Nothing from the Spec II or Nenkai repositories was used.
- Raw outputs are in `D:\GT4_specii\` (outside the repo).

## 1. Inputs

| Disc | Check |
|---|---|
| Online Public Beta, `C:\Users\scott\Downloads\GranTurismo4.iso` | MD5 `3306538778dda2ded87ceaf52c944a98`, matches what Spec II requires |
| Spec II 1.10, `D:\GT4_specii\GT4_SpecII_1.10.iso` | Built by `tools/xdelta_apply.py`: all 440 windows' Adler-32 checks pass, 3,683,418,112 B, MD5 `2c89bc11ccf68dc68f8af39c9e75096a` (the official value) |

## 2. What the Spec II disc is

Spec II changes 3 of the beta's 143 files. The other 140 are byte-identical.

| File | Beta | Spec II |
|---|---|---|
| `CORE.GT4` | 2.27 MB, encrypted game code | **removed** |
| `SCUS_974.36` | 492 KB bootstrap that decrypts and verifies CORE | **6.5 MB plain ELF: the whole game** |
| `GT4.VOL` | 2.41 GB | 3.44 GB. The original entries are untouched. A second TOC ("TOC2") and 1.03 GB of data are appended. The one in-place change is the 516 KB TOC2 table at VOL sector 8887. |

- **The Spec II game code is the beta's code, byte for byte.** The flattened RAM images differ in only 7,721 bytes:
  - one `jal` in crt0 (0x1001E8), redirected to a hook;
  - an 11.5 KB **hook module** at 0x68A480, about 55 functions. Its strings include `toggleGT3Cam`, `toggleTriggerSensitivity`, `overrideLaps`, `toggleMultiCategoryAI` and `ProcessTransmissionMT`.
- **The hook module patches the game at start-up.** It makes 55 word writes, 5 `jal` rewrites and 7 other patches. At least 33 of these land in game code, for example a `jr ra` at 0x20B594, a branch at 0x20B744, and patches at 0x240858, 0x27EAD8, 0x319194 and 0x238000. So the static ELF is not quite the code that runs.
- The 40 Spec II scripts are all Adhoc **v7** (`ADCH007`), stored compressed in the TOC2 data:
  - gtmode is 1.33 MB of bytecode;
  - also arcade, boot, option, setting and `quick-*`, the `specii/*` data modules, car lists and 16 used-car tables.
  - They are plaintext once inflated.
- The beta engine's script loader parses the version number, so it accepts v5 and v7. It has 40 opcodes, against retail's 37.

## 3. Gate G1: the beta CORE (needed only for the plain beta)

`tools/core_beta_unpack.py` reproduces the bootstrap exactly, step by step:
1. A CRC-32C (MSB-first) check.
2. **Salsa20/20** decryption with a 128-bit key from the bootstrap. The nonce is the file's first 8 bytes.
3. Retail-format deflate.
4. A 1024-bit RSA signature over SHA-512 (e = 81001). The modulus is stored in the file itself.

The result is a validated 32 MB RAM image (`D:\GT4_specii\beta\ram.bin`). Spec II needs none of this, because its ELF loads directly.

## 4. Gate G2: how much retail code carries over

Measured with `tools/elf_diff.py`: masked-relocation fingerprints plus 8 matching stages, validated against retail's `functions.csv` with 100% recall.

| Retail code (5.03 MB, 32,173 functions) | Share of bytes | What it means for the beta build |
|---|---:|---|
| Identical after masking | **34%** (20,001 functions) | Reuse retail C: re-point addresses through `remap.csv` |
| Same shape, field offsets or constants differ | 16% | Reuse, but only after a per-class struct audit |
| Modified | 10% | Diff review per function |
| Rewritten | 20% | Recompile from beta MIPS |
| Retail-only | 20% | Not needed |
| *Beta-only code* | *+1.55 MB, 9,503 functions* | Recompile from beta MIPS: mostly UI, race, network, runtime |

- **Our overrides:** 1,067 of the 1,151 override files resolve to a function.
  - 722 replace a function that is identical in the beta, so they re-point through `remap.csv`.
  - 139 are same-shape, 101 modified or rewritten, and 105 replace retail-only functions.
- **Struct drift is real and not uniform:**
  - the car object grew by +0x20 at about +0x400 (the known +0x504 → +0x524);
  - several race classes look like they gained a base class (+0x120);
  - UI widgets moved by +0x14 → +0x4C;
  - `RacePS2Base` grew from +0xCC8 to +0xD8C.
  - Globals move by region, never by one constant shift, so always use the remap table.
- **Caveat:** "identical" is mostly small functions. It covers 74% of functions under 32 B but only 13% of functions of 512 B or more. In practice: **34% safe reuse, 16% audited reuse, and about 50% recompiled from MIPS.** That is roughly 2.5 MB of retail-equivalent code plus 1.55 MB beta-only, against the 1,535 functions (about 5 MB of generated C) we recompile today.
- **Adhoc VM:** 19% of its bytes are identical. The handlers for v7's new definition opcodes are rewritten. Take the beta's own VM through recompilation and redo our 53 adhoc overrides; do not reuse retail's VM.
- **GT Mode natives (569 callbacks):**
  - 34% identical and 32% same-shape;
  - `MQuickWork` 84% identical, `MMemoryCardManager` 79%, `MRaceData` 59%;
  - `MCarData` and `MCourseData` are mostly rewritten.
  - Spec II's scripts use 210 native methods: 190 exist in retail, 9 are new in the beta and 9 are Spec II hook natives.

## 5. Low-level pieces

| Piece | Result |
|---|---|
| VU1 microcode | **Identical to retail.** `vu1_gen.cpp` is reused as is. Side find: retail's image is XOR-LCG encrypted in CORE (seed 0x32277070); decrypting it reproduces `build/vu1_micro.bin` exactly. That closes SWARM-PLAN C10. |
| VU0 microcode | Changed: 0x920 bytes, 11 entries. It already translates cleanly with `vu1_translate.py --name Vu0Exec`; the VU0 table becomes per build. |
| Memory map | Fits. Code runs 0x100000-0x65FBBC, data 0x65FC00-0x7341FC, bss to 0x8D0FAC, heap above. `kRamFirst` (0x600000) and the data window in `game.cpp` must come from the section table, because beta code extends to 0x65FBBC. |
| IOP | The port doesn't load IRX files; its RPC servers stay. Possible new host work: an LGAUD RPC stub (id 0x50494C42, if it is on the boot path); checking the memory-card RPC version (MCMAN and MCSERV grew); ERX/DNAS loading must fail softly. |
| Saves | Folder `BASCUS-97436GAMEDATA`. The beta can **import a licence from a retail GT4 save** (a region table; `us` → `BASCUS-97328GAMEDATA`). Spec II's settings are packed into the online server-address option string, so there is no extra file. No change in save record layout was found yet. |

## 6. Decisions for Stage 2

1. **Build target: Spec II's ELF, as a second executable.** Its code is the beta's code plus the hook, so one build covers Spec II. The plain beta is the same build without the hook. `LoadGame` gets an ELF path next to the CORE path.
2. **The hook module is the main open design question.** The hook rewrites game code at runtime, so the port must apply those effects at build time. Two options:
   - (a) **Recompile the hook as ordinary code and apply its patches to the image before generating C.** Its 55 word writes are static constants, so they can be evaluated offline. This is mechanical and faithful. But our executable would then contain compiled Spec II code, and redistributing that needs the author's permission. Raise this in the contact with TheAdmiester.
   - (b) Generate the Spec II-specific part on the user's machine from their own disc at install time, so it never ships in our download. This is cleaner legally but adds a build step to installation.

   Choose after hearing from the author. (a) is right for development either way.
3. **Code derivation order:**
   - Re-point the 722 identical overrides automatically.
   - Generate C for everything unmatched with `gen_recomp.py` against the Spec II image. Retail's signature tables (`FSIG`, `JALR_SIG`, `passthrough_skip.txt`) need beta equivalents.
   - Audit structs for the 16% same-shape code before reusing decomp C there.
   - Recompile the Adhoc VM; do not reuse retail's.
4. **Revised estimate:** M1-M3 (project, link, boot to title) is 6-10 weeks of agent work; the full GT Mode loop (M4) is 3-4 months in total. Most of the risk is in the recompiled half: the x87, argument-order and passthrough bug classes we fixed on retail will come back. The `tools/check_*.py` suite and PCSX2 bisection are the defence.

## 7. Still open (not blocking)

- TOC2's own table is high-entropy. Its cipher lives in the engine's VOL reader (magic check near 0x46194C); a recompiled engine reads it natively, so offline tools are the only thing that need it.
- The full list of natives the Spec II engine registers (run the registration walker on the Spec II image).
- A VU0 instruction-level diff, the memory-card RPC protocol, and whether LGAUD is on the boot path.
- The PCSX2 reference capture of Spec II (step 8 of the plan). It is not done yet and is needed as the oracle before M3.

## 8. Tools written (untracked, in `tools/`)

| Tools | Purpose |
|---|---|
| `xdelta_apply.py`, `xdelta_decode.py` | Apply and analyse the patch |
| `iso_ls.py`, `iso_diff.py` | ISO9660 listing and diff |
| `vol_ls.py`, `vol_find_toc.py`, `vol_gaps.py`, `vol_tail_scan.py`, `vol_adc_versions.py` | GT4.VOL |
| `core_beta_unpack.py`, `ps2elf_dis.py` | Beta CORE and ELF |
| `elf_diff.py` | Function match and remap |
| `adc_collect.py`, `adc_dump.py`, `adc_census.py` | Adhoc scripts |
| `lowlevel_*.py` | VU, IOP, SIF ids |

Raw outputs (`D:\GT4_specii\`):
- `measure\remap.csv` (retail → beta, 28,246 rows), `measure\funcdiff.md`, `measure\lowlevel.md`
- `scripts\census.md`
- `disc\*`
