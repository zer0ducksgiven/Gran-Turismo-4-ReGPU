# What we take from ReGPU

ReGPU (MIT, https://github.com/zer0ducksgiven/ReGPU) implements the Xbox 360 GPU on D3D12. The
Xenos and the PS2's GS/VU1 are very different machines, but most of ReGPU's host-side engineering
and its renderer research carry over. Its licence is in `third_party/regpu/LICENSE`.

## Taken now

| ReGPU | Here | Changes |
|---|---|---|
| `src/log.*` | `src/host/log.*` | env vars renamed `GT4_*`, log file `gt4.log` |
| `src/png.*` | `src/host/png.*` | none |
| `src/precise_sleep.h` | `src/host/precise_sleep.h` | none |
| `src/render/presenter.*` | `src/host/presenter.*` | rewritten smaller, same structure: always native output size, aspect rectangle, borderless toggle, debug layer switch |

## Next, by milestone

| ReGPU piece | Use here | When |
|---|---|---|
| `renderer.cpp`: descriptor heaps, upload rings, PSO cache, frame fences | GS back end's D3D12 core | M3 |
| `texture.cpp`: change detection by hashing, size-aware hashing, stale-copy detection | GS texture cache (PSMCT32/24/16, PSMT8/4 with CLUTs, swizzled local memory) | M3 |
| EDRAM aliasing views, resolves | GS local memory: one address space viewed as several formats; framebuffer-as-texture feedback | M3 |
| `ucode.cpp`, `hlsl.cpp`, `tools/xenos_dis.cpp` | structure of the VU1 decoder, translator and disassembler | M4 |
| `shader_scan.cpp`, `staticShaders` boot compile | find and precompile all VU1 programs on first boot | M4 |
| `fsr1.hlsl`, `tools/embed_hlsl.py`, `d3dcompiler.cpp` | upscaling; embedded compiled shaders; bundled `d3dcompiler_47.dll` | M3, M7 |
| `debug.cpp`, `tools/regpuctl.py`, `live_switch.*` | debug server: press buttons, screenshots, frame capture, live switches; drives agent-assisted testing | M2 |
| `tools/framecmp.py` | compare frames against reference captures | M6 |
| `docs/xenos-notes.md` method | `docs/gs-notes.md`: what the GS back end had to get right | from M3 |

## Not applicable

The PM4 command processor, Xenos ALU and fetch semantics, EDRAM tiling and predicated tiling,
XenonRecomp's ABI and the `Vd*` kernel exports, and DLSS (64-bit only; see ARCHITECTURE.md).
