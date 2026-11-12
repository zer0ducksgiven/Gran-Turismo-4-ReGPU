# Architecture

GT4 PC is a native Windows port of Gran Turismo 4 (NTSC-U SCUS-97328 v1.01). It is built from
the [gt4-decomp](https://github.com/gustavocanepa/gt4-decomp) sources but is an independent project,
not affiliated with gt4-decomp or GT4 Native.

## The rule: no emulation

No CPU emulation, interpretation or binary translation anywhere. All game code runs as native x86
compiled from C++ source. Where the PS2's hardware did work the game relied on, the port has its own
host implementation running on the PC's CPU and GPU. That's the same model as
[ReGPU](https://github.com/zer0ducksgiven/ReGPU), which implements the Xbox 360's GPU on D3D12 and
translates its shader microcode to HLSL ahead of time.

```
+---------------------------------------------------------------+
| Game code: gt4-decomp C++ compiled for x86-32 (clang-cl)      |
|   Adhoc VM, scripts, UI, race, physics, AI, car/course data   |
+---------------------------------------------------------------+
| HAL (src/hal): the ~622 functions that touched hardware,       |
| replaced in source (gt4-decomp knowledge/hwmap.md):           |
|   render back end (unit_00494578) | SDK kernel/SIF/DMA calls  |
|   VU0 macro maths -> SSE          | scratchpad -> plain memory |
+--------------+-----------------+-----------------+------------+
| GS (src/gs)  | VU1 (src/vu)    | Audio (src/audio)| Platform   |
| D3D12, ReGPU | microcode ->    | SPU2 voices +    | disc/VOL,  |
| model        | HLSL, offline   | SDDRV on WASAPI  | pad, saves |
+--------------+-----------------+-----------------+------------+
| Host: window, presenter, settings, log (src/host)             |
+---------------------------------------------------------------+
```

## Memory: guest addresses are host addresses

The game is a **32-bit** executable, and its process maps PS2 main RAM at the PS2's own addresses
(`src/hal/memory.*`):

| Range | What |
|---|---|
| `0x00600000-0x01FFFFFF` | EE RAM: the game's data (from `0x00617A80`), `.bss`, heaps |
| `0x20600000-...`, `0x30600000-...` | the uncached mirrors: views of the same memory |
| `0x70000000` (16 KB) | scratchpad |
| `0x60000000` | the executable itself (`/BASE`) |

Pointers stored in the game's data files and in data not yet lifted to source therefore stay valid
as they are, and structs keep their PS2 layout because pointers are 4 bytes. The PS2 code range
`0x00100000-0x00617A14` is deliberately unmapped: native code runs instead, and any read of a PS2
code address as data faults there instead of silently returning stale bytes.

Windows already occupies `0x00100000-0x00400000` in a WoW64 process before our code runs. The
executable therefore starts itself again suspended, maps the RAM views into the child, and resumes
it. The child is the game; the parent waits and passes on its exit code.

### Why 32-bit

- The decomp's structs, the data loaded from `GT4.VOL` and the unlifted tables all assume 4-byte
  pointers. A 64-bit build would need every one of them audited, plus a pointer-translation layer.
- 32-bit also allows the identical-address memory map above.
- Cost: DLSS (its SDK is 64-bit only) is unavailable. FSR 1 and other shader-based upscaling are fine.
  The address space is up to 4 GB under WoW64 with `/LARGEADDRESSAWARE`, far more than a 32 MB
  console game needs, even with high-resolution render targets (those live in GPU memory).

Function pointers in unlifted data, such as vtables and callback tables holding PS2 code addresses,
need relocating to native functions. The plan is a build-time table from PS2 address to native
symbol, generated from `config/symbol_addrs.txt`, applied when data is placed.

## Rendering (ReGPU model)

The game's render back end keeps building the PS2's packets: DMA chains of VIF1 data and GIF
packets. The host consumes them instead of PS2 hardware:

1. **DMA/VIF (src/gs, host code):** walks the DMA chains synchronously when the game kicks a
   transfer, and runs VIF1 `UNPACK` into a model of VU1 data memory.
2. **VU1 (src/vu):** GT4's VU1 microcode programs (from the CORE data and the volume) are
   **translated ahead of time** to HLSL compute shaders, or C++ where that fits better. This is the
   equivalent of ReGPU's Xenos `ucode -> HLSL`. It's a translation done once, offline, with the
   output reviewed and checked in as source. Nothing is interpreted at runtime.
3. **GS (src/gs):** GIF packets become D3D12 draws. ReGPU's lessons carry over almost directly:
   - GS local memory as aliasing render targets
   - framebuffer feedback and local-to-local copies, which play the role of Xenos resolves
   - texture formats and CLUTs
   - texture change detection by hashing
   - pipeline caching
4. **Presenter (src/host):** the swap chain is always the window's own size in physical pixels.

### Resolution and ultrawide

- **Internal resolution:** GS coordinates (12.4 fixed point, typically a 640x448 frame) are scaled
  to the output on the host, so geometry renders at native resolution, not upscaled from 448 lines.
  `render_scale` in `gt4.ini` supersamples or undersamples. Post effects that sample the
  framebuffer, such as blur, glare and the CRT-era bloom, need their offsets scaled the same way.
  ReGPU hit the same problem with its resolves.
- **Aspect:** `aspect = native` (the default) draws to the full window: 16:9, 21:9 and 32:9.
  `16:9` and `4:3` pillarbox. Three pieces are needed and are tracked in the roadmap:
  1. **Projection.** The game's camera builds its projection from a 4:3 or 16:9 aspect; GT4 has a
     native widescreen option. The decomp source of that camera code is changed to take
     `Settings::ProjectionAspect()`, with horizontal FOV widened at constant vertical FOV (Hor+).
  2. **Culling.** The frustum used for culling widens with the projection.
  3. **2D layout.** UI pages (`mRenderContextPS2`, the `.mproject` layouts) stay at their designed
     aspect, centred, while 3D fills the screen. Full-screen 2D elements such as fades and
     backgrounds stretch to the full width.
  The GS scissor and offset registers are interpreted in host space, so draws beyond the PS2's
  640-pixel width are kept rather than clipped.
- **Frame rate:** GT4 simulates at 60 Hz. The port runs locked at 60 first. Higher refresh rates
  need presentation interpolation of the game state, which is a later milestone.

## Audio

The PS2's sound runs on the IOP (the I/O processor) through Polyphony's IOP modules. The EE side
talks to them through SIF RPC. Those modules are not in `CORE.GT4` and not in the decomp. The port
replaces them with a native audio engine behind the same RPC interface:

- SPU2-style voices (ADPCM decode, ADSR envelopes, pitch, volume, reverb as a native effect) mixed
  on the CPU and sent to WASAPI. Mixing is native PC DSP code written for these data formats, not
  an emulation of the SPU2's timing.
- The `SDDRV` sequencer and the streaming BGM path (`RaceBGMPS2`, `FileInstrumentStream`) reading
  `sound_gt/` and `carsound/` from the volume.
- Engine sound: `EngineSound` and `GTSOUNDINSTRUMENT` are in the decomp and stay game code. Only
  the voice output they drive is host-side.

## Platform

- **Disc:** the user's own ISO (`src/disc`). `CORE.GT4` is read and checked against its known SHA-1.
  Game data comes from `GT4.VOL` (2.4 GB) in the image.
- **Saves:** memory card calls write to files under the user's profile.
- **Input:** XInput, plus keyboard, mapped to the DualShock 2 pad state the game polls, analog
  pressure included.

## Source layout

| Path | What |
|---|---|
| `src/host` | window, D3D12 presenter, settings, log (log/png/precise_sleep from ReGPU, MIT) |
| `src/hal` | guest memory map; later, replacements for hardware-touching game functions |
| `src/disc` | ISO 9660, CORE.GT4 unpacking; VOL next |
| `src/gs`, `src/vu`, `src/audio` | the subsystems above (empty until their milestones) |
| `src/game` | the imported decomp sources and the build glue that compiles them for x86 |
| `ref/` (git-ignored) | reference checkouts: ReGPU, gt4-decomp |
