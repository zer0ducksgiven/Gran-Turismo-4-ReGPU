"""Reads GT4_PHYS_TRACE files (src/hal/phys_trace.cpp): the race's car blocks after each frame.

  py -3 -P tools/phys_trace.py info A.bin                 frames, cars, a few fields of car 0
  py -3 -P tools/phys_trace.py diff A.bin B.bin           first frame and fields where two runs part
  py -3 -P tools/phys_trace.py strict A.bin B.bin         require complete matching retail traces with one heap delta
  py -3 -P tools/phys_trace.py drift A.bin B.bin [cars]   how far each car's position drifts, by frame

A car block is the conductor's entrant (stride 0x10A0, the Automobile with its sub block at +0x104).
Known fields: dt +0x54C, 1/dt +0x550, engine omega +0x600, gear +0x624, throttle +0x598.
"""
import struct
import sys
from pathlib import Path

HEAD = struct.Struct("<4I")


def load(path, *, strict=False):
    data = Path(path).read_bytes()
    if len(data) < HEAD.size:
        raise ValueError(f"{path}: missing trace header")
    frames = []
    at = 0
    # the conductor block (0x100 bytes) came in later: files without it have the next record
    # right after the cars
    magic, frame, count, size = HEAD.unpack_from(data, 0)
    nxt = HEAD.size + count * size
    clock_size = 0 if not strict and len(data) > nxt + 4 and struct.unpack_from("<I", data, nxt)[0] == 0x52544850 else 0x100
    while at + HEAD.size <= len(data):
        magic, frame, count, size = HEAD.unpack_from(data, at)
        if strict and (magic != 0x52544850 or size != 0x10A0 or not 1 <= count <= 64
                       or at + HEAD.size + clock_size + count * size > len(data)
                       or (frames and frame <= frames[-1][0])):
            raise ValueError(f"{path}: incomplete or invalid retail record at {at:#x}")
        if magic != 0x52544850:
            raise SystemExit(f"{path}: bad record at {at:#x}")
        at += HEAD.size
        clock = data[at: at + clock_size] if clock_size else bytes(0x100)
        at += clock_size
        cars = [data[at + i * size: at + (i + 1) * size] for i in range(count)]
        at += count * size
        frames.append((frame, cars, clock))
    if strict and at != len(data):
        raise ValueError(f"{path}: trailing bytes")
    return frames


def u32(block, off):
    return struct.unpack_from("<I", block, off)[0]


def f32(block, off):
    return struct.unpack_from("<f", block, off)[0]


# Position: the snapshot func_00343ED0 keeps (sub +0x464.. = car +0x568) is the body's previous
# state; the world position the renderer reads is found by `scan` (largest smooth floats).
POS = None


def find_pos(frames):
    """Float triples in car 0 whose values are large and change smoothly frame to frame: the world position."""
    best = []
    cars0 = [c[0] for _, c, _k in frames[: min(len(frames), 1200)] if c]
    if len(cars0) < 60:
        return None
    size = len(cars0[0])
    for off in range(0, size - 12, 4):
        xs = [struct.unpack_from("<3f", b, off) for b in cars0]
        span = max(abs(x[0]) + abs(x[2]) for x in xs)
        if not (10.0 < span < 1e5):
            continue
        steps = [abs(xs[i + 1][0] - xs[i][0]) + abs(xs[i + 1][2] - xs[i][2]) for i in range(len(xs) - 1)]
        moved = sum(steps)
        if moved < 50.0 or max(steps) > 5.0:
            continue
        best.append((moved, off))
    best.sort(reverse=True)
    return [o for _, o in best[:8]]


def cmd_info(path):
    frames = load(path)
    print(f"{path}: {len(frames)} frames, cars {sorted(set(len(c) for _, c, _k in frames))}, frame numbers {frames[0][0]}..{frames[-1][0]}")
    for i in (0, len(frames) // 2, len(frames) - 1):
        n, cars, _k = frames[i]
        if cars:
            b = cars[0]
            print(f"  frame {n}: dt {f32(b, 0x54C):.6f} rate {f32(b, 0x550):.2f} omega {f32(b, 0x600):.1f} throttle {f32(b, 0x598):.2f}")
    k = frames[-1][2]
    print(f"  race clock +0xF898 {u32(k, 0x98)} +0xF89C {u32(k, 0x9C)} (1/3 ms units: {u32(k, 0x98) / 3000:.2f} s)")
    print("  position candidates (car offsets):", [hex(o) for o in (find_pos(frames) or [])])


def is_ptr(block, off, ram_size=0x02000000):
    """A guest RAM address (heap pointers differ between runs and are not physics)"""
    v = struct.unpack_from("<I", block, off)[0]
    return 0x00100000 <= v < ram_size


# Retail entrant pointers observed in the six-car trace. Require the same
# relocation across cars, fields and time. Never broadly mask RAM-like words
# in the rest of the car or the conductor (e.g. small counters).
RELOCATIONS = (0, 4, 8, 12, 16, 0xF8, 0xFC, 0x100, 0xD0C, 0x107C)


def cmd_strict(a, b, *, ram_size=0x02000000):
    fa, fb = load(a, strict=True), load(b, strict=True)
    if len(fa) != len(fb):
        print(f"trace lengths differ: {len(fa)} vs {len(fb)}")
        return 1
    delta = u32(fb[0][1][0], 0) - u32(fa[0][1][0], 0)
    for (ia, ca, ka), (ib, cb, kb) in zip(fa, fb):
        if ia != ib or not ca or len(ca) != len(cb) or ka != kb:
            print(f"frame, car count or conductor mismatch at {ia} / {ib}")
            return 1
        for k, (x, y) in enumerate(zip(ca, cb)):
            if x == y:
                continue
            fixed = bytearray(y)
            for off in RELOCATIONS:
                if is_ptr(x, off, ram_size) and is_ptr(y, off, ram_size) and u32(y, off) - u32(x, off) == delta:
                    fixed[off:off + 4] = x[off:off + 4]
            if x != fixed:
                off = next(i for i, (l, r) in enumerate(zip(x, fixed)) if l != r)
                print(f"first difference at frame {ia}, car {k}, byte {off:#x}")
                return 1
    print(f"{len(fa)} frames match with heap relocation {delta:+#x}")
    return 0


def cmd_diff(a, b):
    fa, fb = load(a), load(b)
    n = min(len(fa), len(fb))
    print(f"{n} frames in common ({len(fa)} / {len(fb)})")
    for i in range(n):
        ca, cb = fa[i][1], fb[i][1]
        ka, kb = fa[i][2], fb[i][2]
        koffs = [o for o in range(0, len(ka), 4) if ka[o:o + 4] != kb[o:o + 4] and not (is_ptr(ka, o) and is_ptr(kb, o))]
        if koffs and any(ka) and any(kb):
            print(f"first difference: frame index {i}, conductor +0xF800 block words " + ", ".join(f"{0xF800 + o:#x}: {u32(ka, o)}/{u32(kb, o)}" for o in koffs[:12]))
            return 1
        if len(ca) != len(cb):
            print(f"frame {i}: car counts {len(ca)} / {len(cb)}")
            return 1
        for k, (x, y) in enumerate(zip(ca, cb)):
            if x != y:
                offs = [o for o in range(0, len(x), 4) if x[o:o + 4] != y[o:o + 4] and not (is_ptr(x, o) and is_ptr(y, o))]
                if not offs:
                    continue
                shown = ", ".join(f"{o:#x}: {f32(x, o):.6g}/{f32(y, o):.6g}" for o in offs[:12])
                print(f"first difference: frame index {i} (frame {fa[i][0]} / {fb[i][0]}), car {k}, {len(offs)} words: {shown}")
                return 1
    print("identical")
    return 0


def cmd_drift(a, b, cars=None):
    fa, fb = load(a), load(b)
    pos = find_pos(fa)
    if not pos:
        raise SystemExit("no position found")
    off = pos[0]
    print(f"position at car +{off:#x}")
    n = min(len(fa), len(fb))
    for i in range(0, n, 60):
        row = []
        for k in range(min(len(fa[i][1]), len(fb[i][1]))):
            if cars and k not in cars:
                continue
            pa = struct.unpack_from("<3f", fa[i][1][k], off)
            pb = struct.unpack_from("<3f", fb[i][1][k], off)
            row.append(sum((p - q) ** 2 for p, q in zip(pa, pb)) ** 0.5)
        print(f"  {i / 60:6.1f} s: " + " ".join(f"{d:8.3f}" for d in row))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    op = sys.argv[1]
    if op == "info":
        cmd_info(sys.argv[2])
    elif op == "diff":
        sys.exit(cmd_diff(sys.argv[2], sys.argv[3]))
    elif op == "strict":
        sys.exit(cmd_strict(sys.argv[2], sys.argv[3]))
    elif op == "drift":
        cmd_drift(sys.argv[2], sys.argv[3], [int(c) for c in sys.argv[4:]] or None)
    else:
        raise SystemExit(__doc__)
