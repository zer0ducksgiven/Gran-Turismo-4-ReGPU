# Roadmap

Each milestone ends in something you can run and check.

## M0: Skeleton (done)

- [x] 32-bit build (CMake, Ninja; MSVC now, clang-cl once installed)
- [x] D3D12 window and flip-model swap chain at any size; borderless fullscreen (Alt+Enter);
      calibration frame showing the picture, 16:9 and 4:3 areas (ultrawide checked at 2560x1080)
- [x] Settings (`gt4.ini`): resolution, aspect native/16:9/4:3, vsync, frame cap, render scale
- [x] Disc: ISO 9660 reader; `CORE.GT4` read, SHA-1 checked, unpacked (entry `0x00100008`)
- [x] Guest memory: EE RAM and mirrors at their PS2 addresses, scratchpad at `0x70000000`; CORE
      data placed at `0x00617A80` and read back through the mirror

## M1: Game code compiles and links natively

- Import a pinned gt4-decomp revision into `src/game` with a manifest (commit, file hashes). It's
  imported, not forked by hand.
- Compile it for x86-32 with clang-cl. Expect to fix ee-gcc 2.96 C++ idioms, GCC extensions,
  inline MIPS assembly, `__attribute__`s and old-ABI vtable assumptions.
- Stub every hardware-touching function (knowledge/hwmap.md: 622 functions) behind `src/hal`, and
  log each stub on first call.
- Data and `.bss` not yet in source: generated from the CORE data section at their addresses, with
  PS2 code pointers relocated to native functions through a generated address-to-symbol table.
- Assembly-only functions (`config/asm_functions.txt`, 289) are rewritten in C++, or stubbed with a log.
- Done when `gt4pc` links with zero unresolved symbols.

## M2: Boots

- The start-up path runs natively up to the Adhoc VM executing its first script.
- `GT4.VOL` reader: the volume's file system (format: Gran Turismo Modding Hub).
- SDK kernel layer: threads, semaphores, alarms and vsync interrupts on Windows threads and timers.
- Done when the log shows the boot scripts running and the first `.mproject` (menu) loading.

## M3: 2D and menus

- DMA/VIF/GIF path on the host; GS on D3D12: sprites, textures, CLUTs, alpha blending, and
  framebuffer copies. Port ReGPU's texture cache and pipeline cache.
- Pad input (XInput, keyboard). Memory card to save files.
- Done when the main menu draws and can be navigated.

## M4: 3D

- VU1 microcode extraction, disassembler (ReGPU's `xenos_dis` is the template), and the translator
  to HLSL compute.
- Car models, courses, lighting, reflections, shadows, sky, post effects (blur, glare).
- Ultrawide: projection, culling and 2D layout changes in the camera and render-context source.
- Done when a race renders correctly at native resolution, including 21:9.

## M5: Sound

- Native audio engine behind the SIF RPC interface: voices, ADPCM, ADSR, reverb, the sequencer,
  streaming BGM and engine sound. WASAPI output.
- Done when menu music, effects and engine sound play in sync during a race.

## M6: Playable

- A full race, then career-mode progression, saves and photo mode.
- Reference comparisons: frames and race telemetry recorded from the original game (PCSX2 used
  only as an offline *reference*, never in the product), compared with ReGPU's `framecmp.py` approach.

## M7: Modern PC

- FSR 1 (from ReGPU), MSAA or SSAA, anisotropic filtering, high-resolution shadows and reflections.
- Higher-refresh presentation via state interpolation; frame pacing.
- 64-bit build investigation, which brings DLSS back.
