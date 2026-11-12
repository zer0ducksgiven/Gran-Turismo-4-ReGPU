# Building the game code

The game's own code is gt4-decomp's C/C++, compiled natively for x86-32. Nothing from the decomp is
edited or forked: a pinned checkout is imported through mechanical rewrites, and anything that needs
more than that gets an override file in this repository.

```bat
git clone https://github.com/gustavocanepa/gt4-decomp third_party\gt4-decomp
git -C third_party\gt4-decomp checkout <commit in src\game\decomp.lock>
py -3 tools\port_import.py     :: -> build\game\src, build\game\include, manifest.json
py -3 tools\port_build.py      :: -> build\game\obj, triage.json, triage.md
py -3 tools\port_link.py       :: -> build\game\gt4game_linkcheck.exe, link.json, link.md
```

Compiler: LLVM 23.1.5 (official release, unpacked into `tools\llvm\`: `clang.exe`, `lld-link.exe`,
`llvm-nm.exe`, Clang's built-in headers). A full compile takes about 13 minutes on 16 threads. Later
runs compile only sources whose import changed, unless you pass `--force`; after a header change, use
`--force`.

## Import (tools/port_import.py)

| Rewrite | Why |
|---|---|
| `long` -> `long long` (code only, not `libstream/`) | ee-gcc's `long` is 8 bytes; this target's is 4. Struct layouts and 64-bit arithmetic depend on it. |
| asm labels get the `_` C prefix | i686 C symbols are `_name`; `__asm__("func_X")` labels must name the same symbol |
| one-instruction MIPS idioms -> C | `min.s max.s abs.s neg.s sqrt.s rsqrt.s add/sub/mul/div.s mov.s plzcw mtc1 mfc1 pref sync ei di vnop` |
| m2c's guessed libc declarations dropped | `s32 memcpy(s32, s32, s32); /* extern */` conflicts with the real declaration |

Headers: `build/game/include` is upstream `include/` with `src/game/include/` laid over it as one
tree. Upstream headers include their siblings by quoted relative path, which a separate override
directory would miss. Port headers so far:

- `gt4port_prelude.h` (force-included)
- `m2c_macros.h` (real `MULT_HI`, `CLZ`, ...; upstream's return 0)
- `spr.h` (scratchpad at its PS2 address)
- `ee_kernel.h` (no `$gp`, no interrupt-exit asm)
- `stl/stl_iterator.h` (stream iterators fenced off)

A file at `src/game/override/<path under src/>` replaces that upstream source entirely. This is
where hardware-touching functions get their native versions.

## Compile (tools/port_build.py)

Target `i686-w64-windows-gnu`: GCC struct and bitfield layout and Itanium C++ names (close to
ee-gcc's), in COFF objects that lld-link combines with the MSVC-ABI host code over a C interface.

| Flag | Why |
|---|---|
| `-fwchar-type=int -fsigned-wchar` | EE `wchar_t` is a 4-byte int; MinGW's is 2 |
| `-fno-auto-import` | data symbols are absolute addresses; no `.refptr` indirection |
| `-fwrapv -fno-strict-aliasing` | MIPS integer wraparound; m2c output type-puns |
| `-msse2 -mfpmath=sse` | single-precision float without x87 excess precision |
| `-fno-exceptions -fno-rtti` | the game's own RTTI and EH tables are data at their PS2 addresses |

## Link (tools/port_link.py)

How each undefined symbol is resolved:

1. **`D_XXXXXXXX` and data names in the symbol tables:** COFF absolute symbols at the PS2 address,
   because the data is mapped there (`src/hal/memory.h`). This covers vtables (`_ZTV<Class>`) too.
2. **Named functions** (`memcpy`, `__builtin_new`, script natives from `config/adhoc_methods.txt`,
   C++ references to `func_X` and its constructors and destructors): `/alternatename` to the native
   `func_<address>`.
3. **PS2 functions no compiled source defines:** a stub that reports the call and exits
   (`src/game/runtime/unimplemented.c`). As override sources land, the stubs disappear.
4. **Compiler runtime:** `src/game/runtime/rt.c` (64-bit division, float conversions, MinGW's stack
   probe and alloca, `sqrtf`, `wcslen`).

The link check is a real `lld-link` of every game object into `gt4game_linkcheck.exe`. Its entry
point only prints that the link resolved; it does not run game code. That starts in M2.

## Known issues (tracked in docs/ROADMAP.md)

- **47 duplicate definitions**: some sources also define helpers they inlined. The link keeps the
  first definition (`/force:multiple`); it should keep the owning file's.
- **libstream keeps a 32-bit `long`**: its long and long long overloads are distinct on the EE.
  Formatting of 64-bit values through iostream may be wrong; the game uses iostream little.
- **iostream methods with gcc 2.96 names** (`flush__7ostream`) do not match Itanium references
  (`_ZN7ostream5flushEv`) and are stubbed. That needs a gcc2-to-Itanium name map.
- **Function pointers in data**: vtables and callback tables in PS2 data still hold PS2 code addresses.
  Relocating them to native functions is the first M2 task.
