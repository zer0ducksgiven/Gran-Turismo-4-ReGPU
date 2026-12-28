# CPU optimizations for small core counts

Set `GT4_ARCH_OPT=1` before launch. The log lists the requested features.
Set any switch below to `0` or `1` to override the group. With the group off,
the shared PATH3 scanner still counts IMAGE fragments and tracks transfer
registers in one pass. The GS still processes the original packet in order.

| Switch | Work avoided | Guard |
| --- | --- | --- |
| `GT4_ARCH_VIF` | Recomputing lengths for runs of up to eight UNPACKs | Recheck every opcode, count, STCYCL and available length. Use the regular parser for interrupts and split payloads. |
| `GT4_ARCH_BORROW` | Copying inline shapes and uploads of at least 1 KiB into the next queue | Each consuming chunk owns the source until retirement. Indirect records still copy. |
| `GT4_ARCH_STATE` | Sending 96 repeated bytes of drawing registers | Compare every byte, restart at each chunk and keep vertex data and side effects per draw. |
| `GT4_ARCH_GEOMETRY` | Rehashing unchanged vertex arrays (opt-in only, not enabled by `GT4_ARCH_OPT=1`) | Compare the input bytes and strip lengths, check mesh generation and ring lifetime. Recompute visibility, transforms and lighting. Uses about 3 MiB; slower than SSE `LookupMesh` on cache-constrained CPUs. |
| `GT4_ARCH_DEPS` | Rescanning previous draws for a readback and copying covered 32-bit pixels individually | Index final destinations as needed. Keep existing fences and fallback for incomplete or ambiguous reads. |
| `GT4_ARCH_SCHED` | Busy waits and excess texture workers on up to four available physical cores | On by itself with one to four cores (`GT4_ARCH_SCHED=0` turns it off). Preserve explicit overrides, VU1 worker and normal behavior on unknown or larger topologies. |
| `GT4_ARCH_WORKERS` | Renderer helper threads (pairing, vertices, blending) beyond the available physical cores: none on two, one on three or four | The same eight partitions run in order on the renderer thread. Unknown topology keeps the normal count. |
| `GT4_ARCH_WAKE` | A nudge arriving just before the DMA walker sleeps, which waited out its timer; game-side waits consuming the walker's event; the walker's 100 µs timer (now a 1 ms backstop, `GT4_DMA_BACKSTOP_US`) | A nudge before arming cancels the sleep. Only the walker waits on the event. Spurious wakes only rescan. The graphics library's normal and chain sends nudge (overrides of `func_004A1140` and `func_004ABA50`, always on). |
| `GT4_ARCH_EEWAIT` | The game thread's yield loops between race pictures: waiting for the VBLANK, for room in the picture pipeline and for the FPS cap | It sleeps on an event that every change it waits for sets (VBLANK, interrupt, thread made ready, picture closed, taken or drawn), never longer than the cap's next start, 2 ms, or 250 µs while it waits on the GPU, which has no event. It then checks the same conditions as before. |
| `GT4_ARCH_PACE` | A finished frame waiting up to a whole period for the FPS cap's next slot, by run (the cap's clock and the game's are not in phase) | The renderer's takes are capped instead (`host::TakePace`, a GCRA): never more than 2 ms sooner than a period after the last take, at most four periods ahead of the cap overall. The rate stays the cap's (unit test). Pictures with no new frame keep the grid. |

## Comparing against main

Use the same disc and build settings. Each output directory must be new.

```sh
bash tests/renderer/run.sh
python -m unittest discover -s tests/renderer
GT4_SPREAD=2 GT4_UNPACK_CHECK=1 GT4_RB_FAST=2 python tools/render_race.py build/check-wet \
    --baseline "$MAIN_EXE" --exe "$ARCH_EXE" --disc "$GT4_DISC" --arch-opt \
    --track tsukuba_wet --physics-hz 360 --steps 180 181 182 183 360 --size 1280 720 --replay-at 90
```

Also run Tsukuba at 360 Hz and Hong Kong with `--profile original_hd` in
place of `--physics-hz 360`. The test slows only the first 0.35 emulated
seconds to 0.1× on both builds. At normal startup speed the display can
retain different logo alpha and odd fields can differ even between main
runs. The race uses fixed presentation phases. RGB, display alpha and camera
matrices must match exactly. GPU replay checks the candidate against itself.

`python tools/phys_trace.py strict A.bin B.bin` checks the conductor and all
car bytes for every recorded frame. It permits a single heap relocation
at ten observed retail pointer offsets. It rejects incomplete records,
different clocks, changed counters and inconsistent relocation deltas.

## Two-core measurements

Tsukuba direct race, six cars, NTSC retail, 360 Hz, 1280×720, native scale,
audio and vsync off. Linux with Proton, RX 7900 XT, Ryzen 7700X pinned
to physical cores 0 and 1 using `taskset -c 0,1` and `GT4_SPREAD=2`.
Two 14-second trials per build and cap reversed launch order on the
second pass. These estimates use CPU runtime from Linux thread schedstat
at seconds 4 and 12 for threads present in both samples, divided by
the game's logged frame rate. Short-lived threads may be missed.

| FPS cap | Main CPU ms/frame | Enabled CPU ms/frame | Main FPS | Enabled FPS |
| ---: | ---: | ---: | ---: | ---: |
| 60 | 13.38 | 10.36 | 59.95 | 59.98 |
| 144 | 11.33 | 9.93 | 143.96 | 144.06 |
| 240 | 7.73 | 6.69 | 217.45 | 234.57 |

Each trial matched 600 simulation frames from main `5123a95`. One enabled
60 FPS trial averaged 44 ms from world state to presentation, versus 18 ms
in the other and 19 ms on main. Check frame age on target hardware before
enabling broadly. Restricting cores on a fast desktop can reproduce contention
but cannot predict performance on a specific older CPU.

## Verification

The final executable passed 11 exact RGB, display alpha and camera comparisons
across the three tracks above, three GPU replays, and a 360-frame physics
comparison per track. The scheduling-only configuration also passed Hong Kong.
The direct 32-bit readback copy has a unit test. The Hong Kong diagnostic
reported only fallback reads in its sampled interval, so it provides no
live confirmation of that fast path. Audio, VR, triple screens, long sessions
and other CPU models still need coverage.

The table above was collected before restoring direct writes for the default
path, adding the worker guard and extracting the row-copy helper. A separate
single pass on the final executable compared main, `GT4_ARCH_SCHED=1` alone
and `GT4_ARCH_OPT=1`. The latter two share the PATH3 scanner.

| FPS cap | Main CPU ms/frame | Scheduling only | All options |
| ---: | ---: | ---: | ---: |
| 60 | 13.49 | 10.24 | 10.50 |
| 144 | 11.08 | 10.16 | 9.92 |
| 240 | 7.89 | 6.67 | 6.83 |

At the 240 cap these runs reached 214.8, 234.5 and 234.3 FPS respectively.
For low core counts, try scheduling first. The differences between the two
branch configurations are too small to rank reliably from one run.

## Second set: workers, recycle, copy, wake

Same machine and race, `GT4_ARCH_SCHED=1` in both columns, workers, wake and
two switches since removed (recycle, copy) added in the second. One executable, 13-second runs, CPU from schedstat
over seconds 4 to 11. Frame age is presentation minus world state.
`GT4_FRAMELOG` now also records when a frame was queued (`ready`) and taken
by the renderer (`picked`); `tools/framelog.py` prints the median of each stage.

| FPS cap | Scheduling only, CPU ms/frame | Plus the four, CPU ms/frame | Scheduling only, FPS | Plus the four, FPS |
| ---: | ---: | ---: | ---: | ---: |
| 60 | 13.57¹, 9.63, 9.59 | 9.64, 9.55, 9.34 | 60.0 | 60.0 |
| 144 | 10.33 | 10.48 | 144.0 | 144.0 |
| 240 | 6.71, 6.87 | 6.72, 6.72 | 238.4, 239.1 | 238.2, 238.6 |

¹ First run of the session.

Single switches at 60 FPS: wake 9.56, workers 9.48, recycle 9.27, copy 9.51.
All of these are within run-to-run noise: **no measurable gain on this race**.
The worker limit only matters in heavy scenes (garage, showroom, in-between
pictures), which this benchmark does not exercise.

At 60 FPS frame age is bimodal in both configurations: 18 ms or 30–39 ms.
The difference is time the finished frame waits in the queue before the
renderer takes it (ready to picked: 0.05 ms, or 12–16 ms), not CPU work or
DMA wake-ups. `GT4_ARCH_WAKE` does not remove it; `GT4_ARCH_PACE` does (below).

`GT4_ARCH_RECYCLE` and `GT4_ARCH_COPY` were removed afterwards: no gain.

All 16 benchmark runs matched 540 physics frames of the reference. With every
switch on, Tsukuba (360 Hz), wet Tsukuba (360 Hz) and Hong Kong (original_hd)
matched 11 frames exactly in RGB and display alpha against the previous
`arch-opt` executable with all switches off, plus the 360-frame physics
traces and three GPU replays.

## Third set: blocking waits and take pacing

Per-thread schedstat on two pinned cores showed the EE (game) thread using
the most CPU: at 60 FPS 4.2 of every 5 seconds went to its VBLANK yield loop
(465,000 `SwitchToThread` calls), at 144 and 240 FPS 3.4 and 3.0 seconds to
the pipeline and cap loop (some two million rounds). Run-queue wait was about
equal to CPU time, so those yields also delayed the other threads.
`GT4_EE_STATS=1` logs this every 5 seconds. With `GT4_DMA_STATS=1` the DMA
walker logs how it found each transfer: in a race, all after a spin, while its
100 µs timer woke some 4,700 times a second and found nothing.

`GT4_ARCH_EEWAIT` replaces the loops with an event wait. `GT4_ARCH_WAKE` now
also lengthens the walker's timer to a 1 ms backstop; the graphics library's
DMA sends nudge the walker. In Hong Kong the backstop still finds some six
VIF1 starts a second, from a path that is not yet nudged.

`GT4_ARCH_PACE` fixes the frame age that was bimodal at 60 FPS. The race starts
its pictures on a max_fps grid of its own, and the presenter slept to a second
grid of the same period. Depending on the phase at startup, a frame finished
just after the presenter fell asleep waited a whole period, and the GS thread
held the next one back meanwhile: 18 ms or 40–70 ms from world state to
presentation for the whole run, on main as well. A lead of one period was not
enough: the game, allowed to make up one late start, filled the queue again.

Same machine and race as above, `GT4_ARCH_SCHED=1` in the reference. CPU is
milliseconds per presented frame, age the mean from world state to present.

| FPS cap | Scheduling only, CPU | `GT4_ARCH_OPT=1`, CPU | Scheduling only, FPS | `GT4_ARCH_OPT=1`, FPS | Scheduling only, age ms | `GT4_ARCH_OPT=1`, age ms |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 60 | 9.78, 9.82 | 7.52, 7.51 | 60.0, 60.0 | 59.9, 59.9 | 26.0, 37.3 | 18.2, 18.3 |
| 144 | 9.98, 10.02 | 5.73, 5.72 | 143.9, 143.9 | 144.0, 144.0 | 19.6, 19.6 | 19.1, 19.1 |
| 240 | 6.74, 6.79 | 5.11, 5.09 | 238.5, 238.1 | 239.5, 239.3 | 21.5, 22.2 | 20.8, 21.1 |

Per thread at 144 FPS (CPU ms per picture): the EE thread fell from 5.65 to
0.82, the DMA walker's switches from 10,600 to 2,900 a second. What is left is
mostly work: DMA and VIF 1.6, renderer 1.3, VU1 0.64, GS and GS back 0.9.
Fusing threads would save at most the remaining switches, some 13,000 a second
over all threads: not tried.

The 99th percentile present interval at 60 FPS is 20 ms with pacing, 17.5–19.4 ms
in the runs where frames waited a period: the queue had hidden the game's own
jitter.

To approximate slower CPUs, the same runs went under a CPU quota
(`systemd-run --user --scope -p CPUQuota=N%`) on the two pinned cores:

| Quota | FPS cap | Scheduling only: FPS, p99 ms | `GT4_ARCH_OPT=1`: FPS, p99 ms |
| ---: | ---: | ---: | ---: |
| 140% | 144 | 142.5, 17.9 | 144.0, 10.6 |
| 100% | 60 | 59.9, 20.7 | 59.9, 20.3 |
| 100% | 144 | 113.0, 45.5 | 143.0, 15.6 |
| 70% | 60 | 59.9, 30.7 | 59.9, 20.6 |
| 70% | 144 | 81.6, 65.2 | 114.2, 48.4 |

Pacing alone at 60 FPS: frame age 18.2–18.3 ms in all of nine runs, where
scheduling alone gave 18–57 ms by run (`GT4_ARCH_EEWAIT` alone: 18 or 67 ms).
At 30 FPS the age fell from 70 to 48 ms (one run each); at 144 and 240 it changed by under 2 ms.

With the game's own cap off (`GT4_FREE_CAP=0`) pacing held 60.0 FPS. Frames
then wait in the queue as before, since the game runs ahead with nothing to pace it.

Every benchmark run (over 70) matched 540 physics frames of the reference. The
final executable with `GT4_ARCH_OPT=1` matched the previous `arch-opt`
executable with all switches off on seven tracks: wet Tsukuba and Tsukuba
(360 Hz), Nürburgring and Grand Valley (360 Hz), New York (60 Hz), Hong Kong
and Monte Carlo (original_hd). That is 23 frames exactly in RGB, display alpha
and camera matrices, seven GPU replays and seven 360-frame physics traces.
The comparison steps the race (`GT4_RACE_FREE=0`); the free-running waits that
`GT4_ARCH_EEWAIT` and `GT4_ARCH_PACE` change are covered by the benchmarks'
physics traces only.

## Fourth set: sound filter, ring hand-off, what did not help

These changes are not behind switches: each gives the same output as before.

Every thread now has a name (`gt4 ...`, visible to profilers and debuggers).
`GT4_THREAD_LIST=t` logs, after `t` seconds, each thread's name, start module
and CPU time. It showed that the 42 ms a second of an unnamed thread was the
SPU2 mixer, not the timer or IPU threads (some 7 ms a second together). The
mixer runs even when muted, because the game reads envelope levels back.

- **Sound filter.** The mixer's default 16-tap sinc filter now runs eight taps
  at a time (SSE2 `pmaddwd`). Samples are 16-bit and no weight is -32768, so
  every product and pair sum is exact. A unit test
  (`tests/renderer/spu2_sinc.cpp`) checks 786,432 histories against the scalar
  filter: every band and phase, extremes and the worst case. The audio thread
  fell from 0.69 to 0.50 ms per picture at 60 FPS.
- **Idle IPU.** With no output pending, the IPU thread waits 50 ms instead of
  500 µs. This drops some 870 idle wakes a second. Intro movie screenshots
  differ from the previous build no more than two runs of the previous build
  differ from each other.
- **Ring hand-off.** The DMA walker batches a picture's VU1 records. When the
  VU1 ring still held records, each batch was appended to it, copying it a
  second time: some 470 MB a second at 144 FPS (`GT4_DMA_STATS=1`: `ringstats`).
  Batches now queue behind the ring's buffer in order, and the VU1 thread takes
  them in turn. The DMA thread's CPU per picture fell from 1.7–1.9 to 1.2 ms at
  144 FPS.

`GT4_DMA_STATS=1` also logs how VIF1 interrupts end (`vifstats`). Four in five
resume within 2 µs. The stall time is a few hundred long waits for the previous
picture, not CPU. `GT4_PHASES=1` logs the renderer's phase sums without
`GT4_PROF`'s sampler.

Tried and not kept:

| Change | Result |
| --- | --- |
| ThinLTO for host code | 5.61 vs 5.66 ms per picture at 144 FPS, within noise |
| Instrumented PGO | Not possible: the bundled LLVM has no Windows profile runtime and no `llvm-profdata` |
| VU1 inline on the DMA thread (`GT4_MTVU=0`) | 7.35 vs 5.66 ms per picture |
| `GT4_DMA_SPINS=64` | About 0.15 ms per picture less CPU, but 111 vs 114 FPS under a 70% quota |
| Fewer renderer barriers | Drawing is ~0.97 of the renderer's ~1.3 ms per picture (~835 draws, 125–145 barriers, ~100 of them display-alpha transitions). The GPU is 18–21% busy. Estimated gain 2–3%, not worth the risk of a GPU hazard |
| Fusing GS and GS back | At most ~0.05 ms per picture |
| Coarser emulated timer | It is the emulated clock: alarm and hsync timing depend on it |

Hong Kong's timer-found VIF1 starts are now some 2.4 a second, each under 1 ms.

The previous `arch-opt` commit (ef5949d) against this one, both with
`GT4_ARCH_OPT=1`, run alternately on the same two pinned cores (CPU ms per
presented frame, two runs each):

| Case | ef5949d | This set |
| --- | ---: | ---: |
| 60 FPS | 7.88, 7.89 | 7.22, 7.36 |
| 144 FPS | 6.08, 6.09 | 5.72, 5.68 |
| 240 FPS | 5.38, 5.35 (235 FPS, p99 10.4 ms) | 4.87, 4.86 (239 FPS, p99 8.6–9.1 ms) |
| 60 FPS, 70% quota | 7.01 | 6.73 |
| 144 FPS, 70% quota: FPS, p99 ms | 107.2, 48.0 | 116.7, 41.9 |
| 144 FPS, 100% quota: FPS, p99 ms | 140.1, 23.5 | 143.0, 12.3 |

Every benchmark run matched 540 physics frames of the reference. Against the
previous `arch-opt` executable with all switches off, the same seven tracks as
above again matched 23 frames exactly in RGB, display alpha and camera
matrices, plus seven GPU replays and seven 360-frame physics traces.

Known limit of `GT4_ARCH_PACE`: in one of 24 runs at 60 FPS (with ef5949d), one
frame stayed queued for most of the run, for a frame age of 36 ms instead of
18 ms. The take pacer's lead of four periods is spent only once. If a hitch
spends it while the game runs at exactly the cap's rate, the queue drains only
when the game falls behind. Refilling the lead would let takes exceed the cap
when the game runs faster than it (menus at 59.94 Hz under a 30 FPS cap). This
is not changed.

## Fifth set: DMA/GIF/GS copies and queues, VU1, SPU2, `gt4_ee_div`, barrier batching

These changes are always on and preserve exact output (all verified by unit
tests and seven-track differential checks).

- **Buffer growth, ring queues, and spare pools.** `Bytes::reserve` now
  allocates with `malloc`, copies `size_` bytes with the executable's SIMD
  `memcpy`, and frees the old block (avoiding Wine `ntdll`'s byte-by-byte
  `HeapReAlloc` copy). `std::deque` queues holding elements larger than 8 bytes
  (`g_vr.more`, `g_bq.chunks`, `g_queueOps`, `g_gsq.chunks`) were replaced with
  `hal::RingQueue` / `std::vector` to avoid MSVC STL's 1-element-per-block
  allocations; spare buffer pool caps were raised to 32 and fresh ring buffers
  pre-sized.
- **DMAC and batch tracking.** `hal::GuestRamSize()` is now inline on the fast
  path (removing cross-TU calls and stack probes on every DMA tag), and
  `g_refDone` uses single-writer release stores instead of `lock xadd`.
  `g_batchSeen` moved from `std::unordered_map` to a generation-stamped flat
  table (`hal::FlatCounter`), and unique per-batch IDs plus `kVuRef` ring pushes
  are skipped when frame interpolation, ultrawide HUD, VR, and batch logs are
  all inactive (`hal::GsNeedsBatchIds()`).
- **GS borrowing and back-thread pools.** Held VU1 ring buffers are wrapped as
  `hal::GsSource` (deduplicated in `BackChunk::Keep`) so `kRecRef` image
  uploads borrow straight into `GsBackThread` without copying. `GsFrame::shapes`
  and `GsFrame::textures` are recycled alongside `prims`, `RunBack` passes
  `shapeIndex` directly to `BackPrim` without a double copy, 512-bit page masks
  use 64-bit `std::countr_zero`, and texture cache frees run on a persistent
  worker thread instead of spawning detached threads.
- **VU1 unpack, shape decode, and `LookupMesh`.** `GT4_ARCH_GEOMETRY` is now
  explicit opt-in (`hal::arch::Explicit`) because its 3.22 MiB byte-compare
  cache hurt VU1 by ~30% on two pinned cores. `LookupMesh` uses three parallel
  SSE2 accumulators with contiguous non-wrapping fast paths and a 128-bit hash
  in the existing 64-byte `Mesh` slot. `DecodeCall` and `TryShape` copy only
  the lighting constant rows read by `shape_math.inl` (`LightRows`), `Box`
  precomputes corner terms and early-outs on frustum clip before `1/w` divides,
  `OneColour` uses SSE2, and `UnpackPlain`/`UnpackRows` add contiguous
  multi-element and unmasked fast paths (`GT4_UNPACK_CHECK=1` now checks both).
- **SPU2 voice-outer mixer.** `Voice::hist` is stored as `int16_t[32]` (one
  cache line) and `SincSampleRow` reduces all 16 taps in 32-bit SSE registers
  (proven overflow-free: `max sum(|w[k]|) = 59,259`, so `|acc| <= 1.94e9 < INT32_MAX`).
  `Mix` processes 256-frame chunks voice-outer with ping-pong `pmon` buffers,
  hoisting invariants, skipping filter evaluation for noise/zero-envelope/zero-volume/unrouted
  voices, fast-pathing `Sustain` `envWait`, and replacing `ReverbStep`'s 24
  modulo operations with conditional add/subtract wrap (`tests/renderer/spu2_mix.cpp`).
- **Exact `gt4_ee_div` fast paths.** By induction on the 25-digit SRT invariant
  (`-bm < rem_k < bm`), the quotient always lies in `{Q24, Q24 + 1}`, and IEEE
  `double` division computes `Q24 = floor(2^24 * ma / mb)` exactly in every
  rounding mode (`1 ULP <= 2^-28 << 2^-24 < 1/mb`). x64 `gt4_ee_div` handles
  power-of-two divisors, `ma == mb`, and `ma > mb` with even `Q24` without a
  stack frame, and moves the slim single-estimate SRT fallback out of line
  (`tests/renderer/ee_div.cpp`).
- **Renderer barrier batching.** Paired colour/alpha and source/destination
  transitions in `src/host/gs_renderer.cpp` are combined into single
  `ResourceBarrier` calls (`TransitionBothAt`, `BarrierBatch`).

Tried and not kept in this set:

| Change | Result |
| --- | --- |
| `ExecuteIndirect` (`[ROOT_CBV(6), DRAW_INDEXED]`) for normal shape runs | +0.08 ms/pic slower on `gt4 render` under vkd3d-proton/RADV (1.44 vs 1.36 ms/pic, alternating A/B at 144 FPS) |

Tools added: `tools/profile_linux.py` (per-thread schedstat, `GT4_FRAMELOG` age/p99,
strict physics verification, and `perf_event_open` IP sampling mapped via `.map`
and Wine PE exports); `tests/renderer/run.sh` now falls back to the bundled
`clang-cl` + Windows SDK under Proton when no host C++ stdlib is installed.

The previous `arch-opt` commit (`5b3b45c`) against this set, both with
`GT4_ARCH_OPT=1`, warm shader cache, alternating runs on the same two pinned
cores (Tsukuba, 6 cars, 360 Hz, 1280×720, native scale):

| Case | `5b3b45c` | This set |
| --- | ---: | ---: |
| 60 FPS | 7.89, 7.88 ms/pic | 6.78, 6.81 ms/pic |
| 144 FPS | 5.87, 5.81 ms/pic | 4.66, 4.69 ms/pic |
| 240 FPS | 5.12, 4.98 ms/pic (238.2 FPS, p99 9.6–10.1 ms) | 3.69, 3.68 ms/pic (239.6 FPS, p99 7.2–7.3 ms) |
| 144 FPS (`audio=1`) | 5.37 ms/pic (`gt4 audio` 27.3 ms/s) | 4.28 ms/pic (`gt4 audio` 17.8 ms/s) |
| 60 FPS, 70% quota | 8.98 ms/pic | 7.15 ms/pic |
| 144 FPS, 70% quota: FPS, CPU, p99 ms | 85.9 FPS, 6.92 ms/pic, 45.2 ms | 104.5 FPS, 5.33 ms/pic, 39.6 ms |
| 144 FPS, 100% quota: CPU, p99 ms | 6.04 ms/pic, 14.1 ms | 5.20 ms/pic, 11.0 ms |

All 20 benchmark runs matched 540 physics frames strictly against the reference.
All 12 C++ renderer unit tests (`tests/renderer/run.sh`) and 26 Python tests
(`tests/renderer`, `tests/automation/test_gt4_auto.py`,
`tests/linux/test_linux_build.py`) passed. With `GT4_SPREAD=2 GT4_UNPACK_CHECK=1
GT4_RB_FAST=2 --arch-opt --replay-at 90`, all seven tracks (`tsukuba_wet`,
`tsukuba`, `nurburgring`, `grandvalley`, `newyork`, `hongkong`, `montecarlo`)
matched `5b3b45c` across all 23 frames with zero RGB and display-alpha pixel
differences, exact camera matrices, seven passing GPU replays, seven 360-frame
strict physics traces, and zero unpack or readback mismatches.
