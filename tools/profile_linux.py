#!/usr/bin/env python3
"""Benchmark and optional perf_event_open IP sampler for gt4pc.exe on Linux/Proton.

Measures:
- FPS, p99 present interval, mean frame age (from GT4_FRAMELOG + gt4.log)
- Per-thread CPU ms/frame, runq-wait ms/frame, switches/s (from /proc/<pid>/task/*/schedstat)
- Optional user-space IP sampling mapped via gt4pc.map and Wine PE DLL exports
- Optional strict physics trace comparison against a reference trace
"""
import argparse
import bisect
import collections
import csv
import ctypes
import mmap
import os
import re
import shutil
import statistics
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_DISC = Path(os.environ.get("GT4_DISC", str(ROOT.parent / "game" / "Gran Turismo 4.iso")))

libc = ctypes.CDLL(None, use_errno=True)
PAGES = 256


def snap_schedstat(pid: str):
    t = time.monotonic()
    v = {}
    for f in Path("/proc", pid, "task").glob("*/schedstat"):
        try:
            v[int(f.parent.name)] = [int(x) for x in f.read_text().split()]
        except OSError:
            pass
    return t, v


def open_perf_ev(tid: int, period_ns: int):
    attr = bytearray(128)
    # PERF_TYPE_SOFTWARE=1, PERF_COUNT_SW_CPU_CLOCK=0
    # sample_type: IP(1) | TID(2) | REGS_USER(1<<12) | STACK_USER(1<<13)
    # bits: exclude_kernel(1<<5) | exclude_hv(1<<6)
    struct.pack_into("<IIQQQQQ", attr, 0, 1, 128, 0, period_ns, 1 | 2 | (1 << 12) | (1 << 13), 0, (1 << 5) | (1 << 6))
    struct.pack_into("<QI", attr, 80, 1 << 7, 256)
    fd = libc.syscall(298, ctypes.c_char_p(bytes(attr)), tid, -1, -1, 0)
    if fd < 0:
        return None
    m = mmap.mmap(fd, (PAGES + 1) * 4096, mmap.MAP_SHARED, mmap.PROT_READ | mmap.PROT_WRITE)
    return [fd, m, 0]


def ring_get(m, base, size, o, n):
    if o + n <= size:
        return bytes(m[base + o : base + o + n])
    return bytes(m[base + o : base + size]) + bytes(m[base : base + n - (size - o)])


def drain_perf(ev, out):
    fd, m, _ = ev
    head = struct.unpack_from("<Q", m, 1024)[0]
    tail = struct.unpack_from("<Q", m, 1032)[0]
    size = PAGES * 4096
    base = 4096
    while tail < head:
        o = tail % size
        hdr = ring_get(m, base, size, o, 8)
        typ, misc, sz = struct.unpack("<IHH", hdr)
        if typ == 9:
            rec = ring_get(m, base, size, o, sz)[8:]
            ip, pid, tid, abi = struct.unpack_from("<QIIQ", rec)
            k = 24
            if abi:
                k += 8
            n = struct.unpack_from("<Q", rec, k)[0]
            k += 8
            stk = struct.unpack_from("<%dQ" % (n // 8), rec, k) if n else ()
            out[tid].append((ip, stk))
        elif typ == 2:
            ev[2] += 1
        tail += sz
    struct.pack_into("<Q", m, 1032, tail)


def load_map(map_path: Path):
    syms, names = [], []
    if not map_path or not map_path.exists():
        return syms, names
    for line in map_path.open(errors="ignore"):
        t = line.split()
        if len(t) >= 4 and re.fullmatch(r"[0-9a-f]{16}", t[2]) and t[0].startswith("0001:"):
            syms.append(int(t[2], 16))
            names.append(t[1] + " [" + re.split(r"[\\/:]", t[-1])[-1] + "]")
    o = sorted(range(len(syms)), key=lambda i: syms[i])
    return [syms[i] for i in o], [names[i] for i in o]


def demangle(n: str):
    m = re.match(r"\?+([^@]+)@(?:([^@]+)@)?", n)
    if m:
        cls = m.group(2)
        if cls and not cls.startswith("$") and cls[0].isalpha():
            return cls + "::" + m.group(1)
        return m.group(1)
    return n


_pecache = {}


def pe_exports(path: str):
    if path in _pecache:
        return _pecache[path]
    r = ([], [])
    try:
        b = open(path, "rb").read()
        o = struct.unpack_from("<I", b, 0x3C)[0]
        opt = o + 24
        nsec = struct.unpack_from("<H", b, o + 6)[0]
        osz = struct.unpack_from("<H", b, o + 20)[0]
        magic = struct.unpack_from("<H", b, opt)[0]
        dd = opt + (112 if magic == 0x20B else 96)
        erva = struct.unpack_from("<I", b, dd)[0]
        secs = [struct.unpack_from("<8sIIII", b, opt + osz + 40 * i) for i in range(nsec)]

        def off(rva):
            for nm, vs, va, rs, rp in secs:
                if va <= rva < va + max(vs, rs):
                    return rva - va + rp
            return None

        e = off(erva)
        nn = struct.unpack_from("<I", b, e + 24)[0]
        fa, na, oa = struct.unpack_from("<III", b, e + 28)
        nf = struct.unpack_from("<I", b, e + 20)[0]
        funcs = struct.unpack_from("<%dI" % nf, b, off(fa))
        names = struct.unpack_from("<%dI" % nn, b, off(na))
        ords = struct.unpack_from("<%dH" % nn, b, off(oa))
        d = {}
        for i in range(nn):
            p = off(names[i])
            d.setdefault(funcs[ords[i]], b[p : b.index(b"\0", p)].decode())
        ks = sorted(d)
        r = (ks, [d[k] for k in ks])
    except Exception:
        pass
    _pecache[path] = r
    return r


def load_proc_maps(pid: str):
    r = []
    for l in open(f"/proc/{pid}/maps"):
        a, perm, off, dev, ino, *f = l.split()
        lo, hi = (int(x, 16) for x in a.split("-"))
        r.append((lo, hi, " ".join(f) if f else "[" + perm + "]"))
    return r


def parse_framelog(csv_path: Path):
    if not csv_path.exists():
        return None, None
    rows = []
    with csv_path.open() as f:
        for x in csv.DictReader(f):
            try:
                rows.append({k: float(v) for k, v in x.items() if v})
            except ValueError:
                pass
    rows = [x for x in rows if "gpuend" in x and "world" in x]
    if len(rows) < 10:
        return None, None
    cut = len(rows) // 4
    rows = rows[cut:]
    intervals = [rows[i]["gpuend"] - rows[i - 1]["gpuend"] for i in range(1, len(rows)) if 0 < rows[i]["gpuend"] - rows[i - 1]["gpuend"] < 200]
    ages = [x["gpuend"] - x["world"] for x in rows if x["gpuend"] > x["world"]]
    p99 = sorted(intervals)[int(len(intervals) * 0.99)] if len(intervals) > 10 else 0.0
    mean_age = statistics.mean(ages) if ages else 0.0
    return mean_age, p99


def run_one(args):
    disc = Path(args.disc)
    if not disc.exists():
        raise SystemExit(f"disc image not found: {disc}")
    work = Path(tempfile.mkdtemp(prefix="gt4bench_"))
    try:
        shutil.copytree(ROOT / "assets" / "fonts", work / "fonts")
        shutil.copy(ROOT / "tools" / "d3dcompiler" / "x64" / "d3dcompiler_47.dll", work / "d3dcompiler_47.dll")
        shutil.copy(ROOT / "linux" / "play.sh", work / "play.sh")
        shutil.copy(args.exe, work / "gt4pc.exe")
        scache = Path(args.shader_cache) if args.shader_cache else None
        if scache and scache.exists():
            shutil.copy(scache, work / "gt4_shaders64.cache")

        (work / "gt4.ini").write_text(
            f"settings_version = 3\nwidth = 1280\nheight = 720\nvsync = false\n"
            f"max_fps = {args.cap}\nphysics_hz = 360\nrender_scale = native\n"
            f"car_detail = original\ngrid_cars = 6\ndisc = {disc}\n"
        )

        flog = work / "framelog.csv"
        ptrace = Path(args.phys_out) if args.phys_out else (work / "phys.bin")
        e = dict(
            os.environ,
            GT4_HIDDEN="1",
            GT4_DISCORD="0",
            GT4_RUN_SECONDS=str(args.seconds),
            GT4_AUDIO=str(args.audio),
            GT4_HFR_STATS="1",
            GT4_CLOCK="42",
            GT4_DIRECT_RACE=args.track,
            GT4_AUTODRIVE="1",
            GT4_FPS_LOG="1",
            GT4_PHYS_DIV="6",
            GT4_SPREAD="2",
            GT4_FRAMELOG="Z:" + str(flog),
            GT4_PHYS_TRACE="Z:" + str(ptrace),
            GT4_PHYS_TRACE_FRAMES="540",
            GT4_ARCH_OPT="1",
        )
        for kv in args.env:
            k, v = kv.split("=", 1)
            e[k] = v

        cmd = ["taskset", "-c", args.cores, "bash", "play.sh", str(disc)]
        if args.quota:
            cmd = ["systemd-run", "--user", "--scope", "-q", "-p", f"CPUQuota={args.quota}%"] + cmd

        out_path = work / "run.out"
        with out_path.open("wb") as out:
            proc = subprocess.Popen(cmd, cwd=work, env=e, stdout=out, stderr=out)
            pid = None
            deadline = time.monotonic() + 15.0
            while time.monotonic() < deadline:
                time.sleep(0.25)
                ids = subprocess.getoutput("pgrep -f gt4pc.exe").split()
                cands = []
                for i in ids:
                    if not i.isdigit():
                        continue
                    try:
                        if work.name.encode() in Path("/proc", i, "cmdline").read_bytes():
                            cands.append(i)
                    except OSError:
                        pass
                if cands:
                    best = max(cands, key=lambda i: len(snap_schedstat(i)[1]))
                    if len(snap_schedstat(best)[1]) > 15:
                        pid = best
                        break
            if not pid:
                proc.kill()
                raise RuntimeError("gt4pc.exe did not start:\n" + out_path.read_text(errors="ignore")[-1000:])

            time.sleep(args.warmup)
            t0, a = snap_schedstat(pid)
            evs = {}
            samples = collections.defaultdict(list)
            tnames = {}
            if args.sample:
                for td in Path("/proc", pid, "task").iterdir():
                    try:
                        tnames[int(td.name)] = (td / "comm").read_text().strip()
                    except OSError:
                        pass
                for tid in tnames:
                    ev = open_perf_ev(tid, args.period_ns)
                    if ev:
                        evs[tid] = ev
                end_at = time.monotonic() + args.measure
                while time.monotonic() < end_at:
                    time.sleep(0.05)
                    for ev in evs.values():
                        drain_perf(ev, samples)
                maps = load_proc_maps(pid)
                for ev in evs.values():
                    os.close(ev[0])
            else:
                time.sleep(args.measure)
            t1, c = snap_schedstat(pid)
            names = {}
            for tid in a.keys() & c.keys():
                try:
                    n = Path("/proc", pid, "task", str(tid), "comm").read_text().strip()
                except OSError:
                    n = "?"
                names.setdefault(n, [0, 0, 0])
                for j in range(3):
                    names[n][j] += c[tid][j] - a[tid][j]
            proc.wait(timeout=30)

        if scache and (work / "gt4_shaders64.cache").exists():
            scache.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(work / "gt4_shaders64.cache", scache)
        log = (work / "gt4.log").read_text(errors="ignore") if (work / "gt4.log").exists() else ""
        fps_vals = [float(v) for ts, v in re.findall(r"\[\s*([\d.]+)\] fps: ([\d.]+)", log) if args.warmup < float(ts) <= args.warmup + args.measure]
        if not fps_vals:
            fps_vals = [float(v) for _, v in re.findall(r"\[\s*([\d.]+)\] fps: ([\d.]+)", log)[-5:]]
        fps = statistics.mean(fps_vals) if fps_vals else 0.0
        span = t1 - t0
        total_ms_s = sum(v[0] for v in names.values()) / 1e6 / span
        total_ms_pic = total_ms_s / fps if fps > 0 else 0.0
        age_ms, p99_ms = parse_framelog(flog)

        phys_status = "no-ref"
        if args.phys_ref and ptrace.exists():
            r = subprocess.run(
                [sys.executable, str(ROOT / "tools" / "phys_trace.py"), "strict", args.phys_ref, str(ptrace)],
                capture_output=True,
                text=True,
            )
            phys_status = "PASS" if r.returncode == 0 else "FAIL: " + (r.stdout + r.stderr).strip()[:120]

        print(
            f"[{args.label}] fps={fps:.2f}  cpu={total_ms_pic:.3f} ms/pic ({total_ms_s:.1f} ms/s)  "
            f"age={age_ms or 0:.2f} ms  p99={p99_ms or 0:.2f} ms  phys={phys_status}"
        )
        for n, v in sorted(names.items(), key=lambda x: -x[1][0])[:12]:
            ms_s = v[0] / 1e6 / span
            ms_p = ms_s / fps if fps > 0 else 0.0
            rq_p = v[1] / 1e6 / span / fps if fps > 0 else 0.0
            if ms_s < 1.0:
                continue
            print(f"   {n:18s}  {ms_p:6.3f} ms/pic ({ms_s:5.1f} ms/s)  runq {rq_p:5.3f}  sw/s {v[2]/span:7.0f}")

        if args.sample and evs:
            syms, sym_names = load_map(Path(args.map)) if args.map else ([], [])
            lost = sum(ev[2] for ev in evs.values())
            print(f"   -- samples: {sum(map(len, samples.values()))} (lost {lost})")

            def where(ip):
                if 0x60000000 <= ip < 0x62000000 and syms:
                    i = bisect.bisect_right(syms, ip) - 1
                    return demangle(sym_names[i].split(" [")[0]) if i >= 0 else "?exe"
                for lo, hi, f in maps:
                    if lo <= ip < hi:
                        if f.lower().endswith(".dll"):
                            b0 = min(l for l, h, g in maps if g == f)
                            ks, ns = pe_exports(f)
                            i = bisect.bisect_right(ks, ip - b0) - 1
                            return Path(f).name + (":" + ns[i] if i >= 0 else "")
                        return Path(f).name
                return "?"

            for tid, ips in sorted(samples.items(), key=lambda x: -len(x[1])):
                ms_s = len(ips) * args.period_ns / 1e6 / span
                if ms_s < 5.0:
                    continue
                cnt = collections.Counter(where(ip) for ip, _ in ips)
                print(f"   -- {tnames.get(tid, str(tid))}: {ms_s:.1f} ms/s")
                for k, v in cnt.most_common(args.top):
                    print(f"      {100*v/len(ips):5.1f}%  {k[:100]}")
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--disc", default=str(DEFAULT_DISC))
    ap.add_argument("--map", default="")
    ap.add_argument("--label", default="run")
    ap.add_argument("--cap", type=int, default=144)
    ap.add_argument("--audio", type=int, default=0)
    ap.add_argument("--track", default="tsukuba")
    ap.add_argument("--cores", default="0,1")
    ap.add_argument("--quota", type=int, default=0)
    ap.add_argument("--seconds", type=int, default=13)
    ap.add_argument("--warmup", type=float, default=3.8)
    ap.add_argument("--measure", type=float, default=7.0)
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--phys-out", default="")
    ap.add_argument("--phys-ref", default="")
    ap.add_argument("--shader-cache", default="")
    ap.add_argument("--sample", action="store_true")
    ap.add_argument("--period-ns", type=int, default=100000)
    ap.add_argument("--top", type=int, default=10)
    args = ap.parse_args()
    run_one(args)


if __name__ == "__main__":
    main()
