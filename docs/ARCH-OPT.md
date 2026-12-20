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
| `GT4_ARCH_GEOMETRY` | Rehashing unchanged vertex arrays | Compare the input bytes and strip lengths, check mesh generation and ring lifetime. Recompute visibility, transforms and lighting. Uses about 3 MiB. |
| `GT4_ARCH_DEPS` | Rescanning previous draws for a readback and copying covered 32-bit pixels individually | Index final destinations as needed. Keep existing fences and fallback for incomplete or ambiguous reads. |
| `GT4_ARCH_SCHED` | Busy waits and excess texture workers on up to four available physical cores | Preserve explicit overrides, VU1 worker and normal behavior on unknown or larger topologies. |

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
