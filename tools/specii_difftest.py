#!/usr/bin/env python3
r"""Adversarial differential test of tools/recomp_full.py (Spec II whole-program translator), build time only.

An independent reference interpreter (tools/specii_refcpu.py: own decoder, own semantics; it imports nothing
of the translator) and the translated C (src/specii/test/difftest.c linked with the generated objects) run
the same random calls; every register, HI/LO, FPU/ACC/condition, VU0 state and every byte written must match.

    py -3 tools/specii_difftest.py real [--funcs 300] [--cases 8] [--seed 1]     # functions of the real image
    py -3 tools/specii_difftest.py fuzz [--progs 4000] [--cases 4] [--seed 1]    # random programs, every opcode
    py -3 tools/specii_difftest.py build --gen DIR --tag NAME [--image PATH]     # harness only

Tier "real": picks functions of build/specii (leaf functions first, then ones with calls: callees run
for real in both runners; a case any runner cannot finish -- hardware, trap, wild pointer, loop -- is dropped).
Tier "fuzz": writes a synthetic image of small random programs (build/specii_dt/fz), translates it with
`recomp_full.py --build`, and compares as above.  Guest memory: the harness is an x86-64 exe that maps
RAM at 0x20000.. like the real map (a 32-bit process cannot: its stack and heap live there).
"""
import argparse
import collections
import json
import os
import pickle
import random
import struct
import subprocess
import sys
import time
from array import array
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import specii_refcpu as R  # noqa: E402

ROOT = os.path.dirname(HERE)
BUILD = os.path.join(ROOT, "build", "specii")
DT = os.path.join(ROOT, "build", "specii_dt")
LLVM = os.path.join(ROOT, "tools", "llvm", "bin")
INC = os.path.join(ROOT, "src", "specii")
M32, M64 = R.M32, R.M64

DATA_BASE, DATA_N = 0x1F00000, 0x8000
STACK_BASE, STACK_N = 0x1F40000, 0x4000
SP_INIT = STACK_BASE + 0x2000
PTR_LO, PTR_SPAN = 0x1F01000, 0x6000
GP_REAL = 0x73C1F0
FUZZ_VU_SPECIAL = False

# --------------------------------------------------------------------------------------- binary layouts
CASE_FMT = "<4I32Q32Q32I2I4Q2I128I4I4I32I"
CASE_SIZE = struct.calcsize(CASE_FMT)
RES_FMT = "<2I32Q32Q32I2I4Q2I128I4I4I32I"
RES_SIZE = struct.calcsize(RES_FMT)


def state_to_case(addr, seed, flags, st):
    vf = [x for reg in st["vf"] for x in reg]
    return struct.pack(CASE_FMT, addr, seed, flags, 0, *st["gpr"], *st["up"], *st["f"], st["facc"], st["fcr31"],
                       st["hi"], st["lo"], st["hi1"], st["lo1"], st["sa"], 0, *vf, *st["vacc"],
                       st["vq"], st["vi_i"], st["vr"], 0, *st["vi"])


def unpack_res(buf, off):
    t = struct.unpack_from(RES_FMT, buf, off)
    i = 2
    st = {"status": t[0], "ndiff": t[1]}
    st["gpr"] = list(t[i:i + 32]); i += 32
    st["up"] = list(t[i:i + 32]); i += 32
    st["f"] = list(t[i:i + 32]); i += 32
    st["facc"], st["fcr31"] = t[i], t[i + 1]; i += 2
    st["hi"], st["lo"], st["hi1"], st["lo1"] = t[i:i + 4]; i += 4
    st["sa"] = t[i]; i += 2
    st["vf"] = [list(t[i + 4 * r:i + 4 * r + 4]) for r in range(32)]; i += 128
    st["vacc"] = list(t[i:i + 4]); i += 4
    st["vq"], st["vi_i"], st["vr"], st["info"] = t[i:i + 4]; i += 4
    st["vi"] = list(t[i:i + 32])
    off += RES_SIZE
    diff = {}
    for k in range(st["ndiff"]):
        a, v = struct.unpack_from("<II", buf, off + 8 * k)
        diff[a] = v
    off += 8 * st["ndiff"]
    return st, diff, off


# --------------------------------------------------------------------------------------- the fill pattern
def gen_fill(seed, nbytes):
    """the harness's xorshift32 pattern (difftest.c gen_word), as little endian bytes"""
    s = seed or 1
    out = array("I")
    for _ in range(nbytes // 4):
        s ^= (s << 13) & M32; s ^= s >> 17; s ^= (s << 5) & M32
        r = s
        s ^= (s << 13) & M32; s ^= s >> 17; s ^= (s << 5) & M32
        v = s
        k = r & 7
        if k < 2:
            w = v & 0xFF
        elif k == 2:
            w = PTR_LO + ((v % PTR_SPAN) & ~3)
        elif k == 3:
            w = (v & 0x80000000) | ((118 + ((v >> 23) & 0xFF) % 24) << 23) | (v & 0x7FFFFF)
        elif k == 4:
            w = 0
        elif k == 5:
            w = v
        elif k == 6:
            w = (-(v & 0xFF)) & M32
        else:
            w = PTR_LO + ((v % PTR_SPAN) & ~15)
        out.append(w)
    return out.tobytes()


# --------------------------------------------------------------------------------------- harness build
ARCH = os.environ.get("GT4_DT_ARCH", "x64")          # x64 | x86 (i686-w64-windows-gnu, the shipping target)
INC = os.environ.get("GT4_DT_INC", INC)               # a directory holding a (mutated) ee_ctx.h, for mutation tests


def clang_args(opt="-O1"):
    if ARCH == "x86":
        return [os.path.join(LLVM, "clang.exe"), "--target=i686-w64-windows-gnu", "-msse2", "-mfpmath=sse", "-fwrapv",
                "-fno-strict-aliasing", "-ffp-contract=off", "-fno-math-errno", opt, "-w", f"-I{INC}"]
    return [os.path.join(LLVM, "clang.exe"), "--target=x86_64-pc-windows-msvc", "-fwrapv", "-fno-strict-aliasing",
            "-ffp-contract=off", "-fno-math-errno", opt, "-w", f"-I{INC}"]


def build_harness(gen_dir, tag, log=print):
    tag = tag + ("_x86" if ARCH == "x86" else "") + (os.environ.get("GT4_DT_TAG", ""))
    out = os.path.join(DT, tag)
    objdir = os.path.join(out, "obj")
    os.makedirs(objdir, exist_ok=True)
    srcs = [os.path.join(ROOT, "src", "specii", "test", "difftest.c"), os.path.join(ROOT, "src", "specii", "ee_fpu.c")]
    srcs += sorted(os.path.join(gen_dir, f) for f in os.listdir(gen_dir) if f.endswith(".c"))
    hdr = os.path.getmtime(os.path.join(INC, "ee_ctx.h"))
    errs = []

    def comp(src):
        obj = os.path.join(objdir, os.path.basename(src) + ".o")
        if os.path.exists(obj) and os.path.getmtime(obj) >= max(os.path.getmtime(src), hdr):
            return obj
        r = subprocess.run(clang_args("-O0" if src.endswith("difftest.c") else "-O1") + ["-c", src, "-o", obj],
                           capture_output=True, text=True)
        if r.returncode:
            errs.append(r.stderr[:3000])
        return obj
    t0 = time.time()
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        objs = list(ex.map(comp, srcs))
    if errs:
        raise SystemExit("compile errors:\n" + errs[0])
    sdk = r"C:\Program Files (x86)\Windows Kits\10\Lib"
    ver = sorted(os.listdir(sdk), reverse=True)[0]
    k32 = os.path.join(sdk, ver, "um", "x86" if ARCH == "x86" else "x64", "kernel32.lib")
    exe = os.path.join(out, "difftest.exe")
    link = (["/machine:x86", "/base:0x40000000", "/fixed", "/dynamicbase:no"] if ARCH == "x86"
            else ["/machine:x64", "/dynamicbase", "/highentropyva", "/largeaddressaware"])
    entry = "difftest_main"
    r = subprocess.run([os.path.join(LLVM, "lld-link.exe"), "/nologo", *link, "/subsystem:console",
                        f"/entry:{entry}", "/nodefaultlib", f"/out:{exe}", *objs, k32], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("link failed:\n" + (r.stderr + r.stdout)[:3000])
    log(f"harness {tag}: built in {time.time() - t0:.0f} s")
    return exe


# --------------------------------------------------------------------------------------- reference worker
_W = {}


def init_worker(image_path):
    img = open(image_path, "rb").read()
    full = img.ljust(R.RAM_HI, b"\0")[:R.RAM_HI]
    m = R.Mem(full)
    m.code = bytes(full)
    _W["mem"] = m


def ref_run(job):
    """job: (case_id, addr, seed, flags, state, step_limit) -> (case_id, status, reason, state, diff, cov)"""
    cid, addr, seed, flags, st, limit = job
    m = _W["mem"]
    m.ram[DATA_BASE:DATA_BASE + DATA_N] = gen_fill(seed, DATA_N)
    m.ram[STACK_BASE:STACK_BASE + STACK_N] = gen_fill(seed ^ 0x9E3779B9, STACK_N)
    m.spad[:] = gen_fill(seed ^ 0x85EBCA6B, R.SPAD_SIZE) if flags & 1 else bytes(R.SPAD_SIZE)
    m.vum[:] = gen_fill(seed ^ 0xC2B2AE35, R.VUM_SIZE) if flags & 2 else bytes(R.VUM_SIZE)
    cpu = R.Cpu(m)
    cpu.r = list(st["gpr"]); cpu.u = list(st["up"]); cpu.f = list(st["f"])
    cpu.facc = st["facc"]; cpu.fcr31 = st["fcr31"] & R.FCR31_MASK
    cpu.hi, cpu.lo, cpu.hi1, cpu.lo1, cpu.sa = st["hi"], st["lo"], st["hi1"], st["lo1"], st["sa"]
    cpu.vf = [list(x) for x in st["vf"]]
    cpu.vacc = list(st["vacc"]); cpu.vq, cpu.vi_i, cpu.vr = st["vq"], st["vi_i"], st["vr"]
    cpu.vi = list(st["vi"])
    cpu.r[0] = cpu.u[0] = 0
    m.logging = True
    m.log = []
    m.low = False
    status, reason = "ok", ""
    try:
        cpu.run(addr, limit)
    except R.Fault as e:
        status, reason = "fault", hex(e.args[0]) if e.args else ""
    except R.Unsupported as e:
        status, reason = "unsup", str(e)
    except RecursionError:
        status, reason = "unsup", "recursion"
    diff = m.diff_and_undo()
    m.logging = False
    out = {"gpr": cpu.r, "up": cpu.u, "f": cpu.f, "facc": cpu.facc, "fcr31": cpu.fcr31, "hi": cpu.hi, "lo": cpu.lo,
           "hi1": cpu.hi1, "lo1": cpu.lo1, "sa": cpu.sa, "vf": cpu.vf, "vacc": cpu.vacc, "vq": cpu.vq,
           "vi_i": cpu.vi_i, "vr": cpu.vr, "vi": cpu.vi}
    cov = dict(cpu.cov)
    if m.low:
        cov["__low"] = 1
    return cid, status, reason, out if status == "ok" else None, diff if status == "ok" else None, cov, cpu.steps


# --------------------------------------------------------------------------------------- state generation
def rand_float_bits(rng, exp_lo=110, exp_hi=145):
    return (rng.getrandbits(1) << 31) | (rng.randint(exp_lo, exp_hi) << 23) | rng.getrandbits(23)


def rand_ptr(rng, align=None):
    a = align if align else rng.choices([16, 8, 4, 1], [80, 8, 8, 4])[0]
    return PTR_LO + (rng.randrange(0, PTR_SPAN) & ~(a - 1))


def rand_gpr(rng, ptr=False):
    if ptr:
        return rand_ptr(rng)
    k = rng.choices(range(10), [22, 6, 5, 6, 3, 8, 6, 12, 7, 3])[0]
    if k == 0: return rng.randrange(0, 40)
    if k == 1: return (-rng.randrange(1, 40)) & M64
    if k == 2: return rand_ptr(rng, 16)
    if k == 3: return rand_ptr(rng)
    if k == 4: return rng.getrandbits(32) | (rng.choice((0, M32 << 32)))
    if k == 5: return rand_float_bits(rng)
    if k == 6: return rng.getrandbits(64)
    if k == 7: return rng.choice((0, 1, 2, 3, 4, 8, 15, 16, 31, 32, 255, 256, 0x7FFF, 0x8000, 0xFFFF, 0x10000, M32, 0x80000000, 0x7FFFFFFF, M64))
    if k == 8: return rng.getrandbits(8) * 0x01010101 & M64
    return rng.getrandbits(16)


def rand_vfloat(rng):
    r = rng.random()
    if FUZZ_VU_SPECIAL and r > 0.97:
        return rng.getrandbits(32)
    if r < 0.08: return 0
    if r < 0.12: return 0x80000000
    return rand_float_bits(rng, 112, 142)


EE_SPECIAL_F = [0x00800000, 0x7F7FFFFF, 0x7FFFFFFF, 0xFFFFFFFF, 0x80000000, 0x00000001, 0x007FFFFF, 0x7F800000, 0xFF800000, 0x3F800000,
                0xBF800000, 0x4B000000, 0x4EFFFFFF, 0x4F000000, 0xCF000000, 0x4F800000, 0xC0000000, 0x3F000000, 0x00000000, 0x7F000000]


def gen_state(rng, ptr_regs=(), gp=GP_REAL, vu=True, ptr_arg_prob=0.4, fuzz=False):
    st = {}
    g = [0] * 32
    u = [0] * 32
    for r in range(1, 32):
        isptr = r in ptr_regs and (fuzz or rng.random() < 0.92)
        if not isptr and 4 <= r <= 7 and rng.random() < ptr_arg_prob:
            isptr = True
        g[r] = rand_ptr(rng, 16) if (isptr and fuzz) else rand_gpr(rng, isptr)
        u[r] = rng.getrandbits(64) if rng.random() < 0.5 else rng.choice((0, 0, M64, rng.getrandbits(8)))
    g[28] = gp
    g[29] = SP_INIT
    g[31] = R.SENTINEL
    st["gpr"], st["up"] = g, u
    st["f"] = [rng.choice((rand_float_bits(rng, 100, 150), rand_float_bits(rng, 100, 150), rand_float_bits(rng, 100, 150),
                           0, rng.getrandbits(32), rng.randrange(0, 100), 0x3F800000) + ((rng.choice(EE_SPECIAL_F),) * 3 if fuzz else ()))
               for _ in range(32)]
    st["facc"] = rng.choice((rand_float_bits(rng), rng.choice(EE_SPECIAL_F))) if fuzz else rand_float_bits(rng)
    st["fcr31"] = (rng.getrandbits(1) << 23)
    st["hi"], st["lo"], st["hi1"], st["lo1"] = (rng.getrandbits(64) if rng.random() < 0.5 else R.u64s32(rng.getrandbits(32)) for _ in range(4))
    st["sa"] = rng.randrange(0, 128) if rng.random() < 0.7 else (rng.randrange(0, 16) << 3)
    vf = [[rand_vfloat(rng) for _ in range(4)] for _ in range(32)]
    vf[0] = [0, 0, 0, 0x3F800000]
    st["vf"] = vf
    st["vacc"] = [rand_vfloat(rng) for _ in range(4)]
    st["vq"], st["vi_i"] = rand_vfloat(rng), rand_vfloat(rng)
    st["vr"] = 0x3F800000 | rng.getrandbits(23)
    vi = [rng.randrange(0, 250) if rng.random() < 0.8 else rng.getrandbits(16) for _ in range(32)]
    vi[0] = 0
    for k in range(16, 32):
        vi[k] = rng.getrandbits(32) if k not in (18,) else rng.getrandbits(24)
    vi[18] = rng.getrandbits(24)
    st["vi"] = vi
    return st


# --------------------------------------------------------------------------------------- comparison
def compare(c, ref, rdiff):
    """c: C result state (+diff handled by caller), ref: reference state; -> list of mismatch descriptions"""
    bad = []
    for r in range(32):
        if c["gpr"][r] != ref["gpr"][r]:
            bad.append(f"gpr[{r}] lo C={c['gpr'][r]:016x} ref={ref['gpr'][r]:016x}")
        if c["up"][r] != ref["up"][r]:
            bad.append(f"gpr[{r}] hi C={c['up'][r]:016x} ref={ref['up'][r]:016x}")
        if c["f"][r] != ref["f"][r]:
            bad.append(f"f[{r}] C={c['f'][r]:08x} ref={ref['f'][r]:08x}")
    for k in ("facc", "fcr31", "hi", "lo", "hi1", "lo1", "sa", "vq", "vi_i", "vr"):
        cv, rv = c[k], ref[k]
        if cv != rv:
            bad.append(f"{k} C={cv:x} ref={rv:x}")
    for r in range(32):
        if c["vf"][r] != ref["vf"][r]:
            bad.append(f"vf[{r}] C={[hex(x) for x in c['vf'][r]]} ref={[hex(x) for x in ref['vf'][r]]}")
        if c["vi"][r] != ref["vi"][r]:
            bad.append(f"vi[{r}] C={c['vi'][r]:x} ref={ref['vi'][r]:x}")
    if c["vacc"] != ref["vacc"]:
        bad.append(f"vacc C={[hex(x) for x in c['vacc']]} ref={[hex(x) for x in ref['vacc']]}")
    return bad


def compare_mem(cdiff, rdiff):
    bad = []
    for a in sorted(set(cdiff) | set(rdiff)):
        if cdiff.get(a) != rdiff.get(a):
            bad.append(f"mem[{a:08x}] C={cdiff.get(a)} ref={rdiff.get(a)}")
            if len(bad) >= 6:
                break
    return bad


# --------------------------------------------------------------------------------------- run the C side
def run_c(exe, image_path, cases, workdir, log=print, timeout=90, nproc=12):
    """cases: list of packed Case bytes.  -> list of (state, diff) or ('hang',) / ('crash',) per case"""
    os.makedirs(workdir, exist_ok=True)
    n = len(cases)
    per = max(1, (n + nproc - 1) // nproc)
    jobs = []
    for k in range(0, n, per):
        jobs.append((k, cases[k:k + per]))
    results = [None] * n

    def work(job):
        base, chunk = job
        pos = 0
        guard = 0
        while pos < len(chunk):
            guard += 1
            sub = chunk[pos:]
            cpath = os.path.join(workdir, f"c_{base}_{pos}.bin")
            rpath = os.path.join(workdir, f"r_{base}_{pos}.bin")
            with open(cpath, "wb") as f:
                f.write(struct.pack("<I", len(sub)) + b"".join(sub))
            if os.path.exists(rpath):
                os.remove(rpath)
            try:
                p = subprocess.run([exe, image_path, cpath, rpath], timeout=timeout, capture_output=True)
                rc = p.returncode
            except subprocess.TimeoutExpired:
                rc = "timeout"
            buf = open(rpath, "rb").read() if os.path.exists(rpath) else b""
            off = 0
            done = 0
            while off + RES_SIZE <= len(buf):
                try:
                    st, diff, off2 = unpack_res(buf, off)
                except struct.error:
                    break
                if off2 > len(buf):
                    break
                results[base + pos + done] = (st, diff)
                off = off2
                done += 1
            os.remove(cpath)
            os.remove(rpath) if os.path.exists(rpath) else None
            pos += done
            if pos < len(chunk):
                results[base + pos] = ("hang" if rc == "timeout" else f"crash rc={rc}",)
                pos += 1
        return None
    with ThreadPoolExecutor(max_workers=nproc) as ex:
        list(ex.map(work, jobs))
    return results


# --------------------------------------------------------------------------------------- real tier: analysis
SUPPORTED_SKIP = {"syscall", "break", "tge", "tgeu", "tlt", "tltu", "teq", "tne", "tgei", "tgeiu", "tlti", "tltiu", "teqi", "tnei",
                  "mfc0", "mtc0", "vcallms", "vcallmsr", "unknown", "phmadh", "phmsbh", "pdivbw"}
BASE_USERS = {"lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "lq", "sb", "sh", "sw", "sd", "sq", "lwc1", "swc1", "lqc2", "sqc2",
              "lwl", "lwr", "ldl", "ldr", "swl", "swr", "sdl", "sdr"}
VUM_OPS = {"vlqi", "vlqd", "vsqi", "vsqd", "vilwr", "viswr"}


def scan_function(img, addr, size):
    info = {"addr": addr, "size": size, "mn": collections.Counter(), "ptr": set(), "call": False, "spad": False, "vum": False,
            "skip": False, "jrx": False, "bad": []}
    for pc in range(addr, addr + size, 4):
        w = struct.unpack_from("<I", img, pc)[0]
        d = R.decode(w)
        n = d[0]
        info["mn"][n] += 1
        if n in BASE_USERS and d[1]:
            info["ptr"].add(d[1])
        if n in ("jal", "jalr"):
            info["call"] = True
        if n == "jr" and d[1] != 31:
            info["jrx"] = True
        if n == "lui" and d[5] in (0x7000, 0x1000, 0x1100, 0x1200, 0x1400):
            info["spad" if d[5] == 0x7000 else "hw"] = True
        if n in VUM_OPS:
            info["vum"] = True
        if n in SUPPORTED_SKIP:
            info["skip"] = True
            info["bad"].append(n)
    return info


def load_functions():
    import csv
    fs = []
    with open(os.path.join(BUILD, "functions.csv")) as f:
        for row in csv.DictReader(f):
            fs.append((int(row["addr"], 16), int(row["size"])))
    fs.sort()
    return fs


def load_entries(gen):
    es = []
    for ln in open(os.path.join(gen, "functable.c")):
        if ln.startswith("{0x"):
            es.append(int(ln[3:11], 16))
    return es


def pick_functions(img, fs, entries, nfuncs, rng, log):
    infos = {}
    for a, sz in fs:
        if sz > 4096 or sz < 8:
            continue
        infos[a] = scan_function(img, a, sz)
    cand = [i for i in infos.values() if not i["skip"] and not i.get("hw")]
    log(f"{len(infos)} functions <= 4 KB, {len(cand)} without syscall/trap/cop0/hw-base")
    byop = collections.defaultdict(list)
    for i in cand:
        for n in i["mn"]:
            byop[n].append(i)
    chosen = {}
    order = sorted(byop, key=lambda n: len(byop[n]))
    for n in order:
        lst = byop[n]
        # prefer small leaf functions, but take one with calls and one big too
        leafs = sorted([i for i in lst if not i["call"]], key=lambda i: i["size"])
        calls = sorted([i for i in lst if i["call"]], key=lambda i: i["size"])
        k = 0
        for pool, want in ((leafs[:6], 2), (calls[:6], 1), (leafs[6:], 1)):
            pool = list(pool)
            rng.shuffle(pool)
            for i in pool:
                if want <= 0:
                    break
                if i["addr"] not in chosen:
                    chosen[i["addr"]] = i
                    want -= 1
    log(f"coverage pass picked {len(chosen)} functions for {len(byop)} mnemonics")
    rest = [i for i in cand if i["addr"] not in chosen]
    rng.shuffle(rest)
    leaf = [i for i in rest if not i["call"] and i["size"] >= 48]
    calls = [i for i in rest if i["call"] and i["size"] >= 96]
    while len(chosen) < nfuncs and (leaf or calls):
        for pool in (leaf, calls, leaf):
            if pool and len(chosen) < nfuncs:
                i = pool.pop()
                chosen[i["addr"]] = i
    # functions with jump tables
    try:
        jt = json.load(open(os.path.join(BUILD, "jumptables.json")))
        tf = [int(t["func"], 16) for t in jt["tables"]]
        rng.shuffle(tf)
        got = 0
        for a in tf:
            if a in infos and not infos[a]["skip"] and not infos[a].get("hw") and a not in chosen and infos[a]["size"] <= 2048:
                chosen[a] = infos[a]
                got += 1
                if got >= 12:
                    break
        log(f"added {got} jump-table functions")
    except Exception as e:
        log("jump tables: " + str(e))
    return list(chosen.values()), infos


# --------------------------------------------------------------------------------------- driver common
def make_cases(items, per_func, seed, extra_tries=2):
    """items: list of (addr, info) -> list of jobs (cid, addr, seed, flags, state, limit)"""
    jobs = []
    cid = 0
    for addr, info in items:
        rng = random.Random((seed << 32) ^ addr)
        for k in range(per_func * extra_tries):
            cs = rng.getrandbits(32) | 1
            flags = (1 if info.get("spad") or rng.random() < 0.1 else 0) | (2 if info.get("vum") or rng.random() < 0.1 or info.get("fuzz") else 0)
            st = gen_state(rng, info.get("ptr", ()), gp=info.get("gp", GP_REAL), fuzz=bool(info.get("fuzz")))
            jobs.append((cid, addr, cs, flags, st, info.get("limit", 120000)))
            cid += 1
    return jobs


def execute(jobs, image_path, exe, tag, log, per_func_target, nref=14):
    """run the reference on all jobs, then C on the ones that completed; -> records"""
    t0 = time.time()
    with ProcessPoolExecutor(max_workers=nref, initializer=init_worker, initargs=(image_path,)) as ex:
        res = list(ex.map(ref_run, jobs, chunksize=4))
    log(f"reference: {len(jobs)} cases in {time.time() - t0:.0f} s")
    by_func = collections.defaultdict(list)
    for j, r in zip(jobs, res):
        by_func[j[1]].append((j, r))
    keep = []
    stat = collections.Counter()
    reasons = collections.Counter()
    for addr, lst in by_func.items():
        n_ok = 0
        for j, r in lst:
            stat[r[1]] += 1
            if r[1] != "ok":
                reasons[(r[1], (r[2] if r[2].startswith("op ") else r[2].split(" ")[0]) if r[1] == "unsup" else "")] += 1
            elif n_ok < per_func_target:
                keep.append((j, r))
                n_ok += 1
    log(f"reference outcomes: {dict(stat)}")
    log("  top reasons: " + ", ".join(f"{k[0]}:{k[1]}={v}" for k, v in reasons.most_common(25)))
    packed = [state_to_case(j[1], j[2], j[3], j[4]) for j, r in keep]
    t0 = time.time()
    cres = run_c(exe, image_path, packed, os.path.join(DT, tag, "run"), log)
    log(f"C: {len(packed)} cases in {time.time() - t0:.0f} s")
    return keep, cres, by_func, stat, reasons


def report(keep, cres, tag, log, extra=None):
    mism = []
    ok = 0
    cov = collections.Counter()
    funcs_ok = set()
    funcs_all = set()
    skipped_low = 0
    for (j, r), c in zip(keep, cres):
        funcs_all.add(j[1])
        if c is None or len(c) == 1:
            mism.append((j, r, [f"C run: {c[0] if c else 'no result'}"], c))
            continue
        cst, cdiff = c
        bad = []
        if ARCH == "x86" and (r[5].get("__low") or (cst["status"] == 1 and cst["info"] < 0x400000)):
            skipped_low += 1                      # i686 child cannot map guest data below 0x400000
            continue
        if cst["status"] != 0:
            bad.append(f"C status {cst['status']} info {cst['info']:08x} (ref completed)")
        else:
            bad = compare(cst, r[3], r[4]) + compare_mem(cdiff, r[4])
        if bad:
            mism.append((j, r, bad, c))
        else:
            ok += 1
            funcs_ok.add(j[1])
            for k, v in r[5].items():
                if k != "__low":
                    cov[k] += v
    if skipped_low:
        log(f"  skipped (i686: C access below 0x400000, not mappable): {skipped_low}")
    log(f"RESULT {tag}: cases compared {len(keep) - skipped_low}, identical {ok}, mismatching {len(mism)}; functions with a passing case {len(funcs_ok)} of {len(funcs_all)}")
    return mism, cov, funcs_ok, funcs_all


def classify_mismatches(mism, log, limit=25):
    groups = collections.defaultdict(list)
    for j, r, bad, c in mism:
        key = bad[0].split(" ")[0].split("[")[0]
        groups[(j[1], key)].append((j, r, bad))
    log(f"{len(mism)} mismatches in {len(set(j[1] for j, _, _, _ in mism))} functions")
    for k, lst in sorted(groups.items(), key=lambda kv: -len(kv[1]))[:limit]:
        j, r, bad = lst[0]
        log(f"  {k[0]:08x} first-diff={k[1]} x{len(lst)}: {bad[0]}")
        for b in bad[1:4]:
            log(f"        {b}")
    return groups


# --------------------------------------------------------------------------------------- the commands
def cmd_build(args):
    exe = build_harness(args.gen, args.tag)
    print(exe)


def cmd_real(args):
    log = print
    gen = os.path.join(BUILD, "gen")
    image_path = os.path.join(BUILD, "image.bin")
    img = open(image_path, "rb").read()
    rng = random.Random(args.seed)
    exe = build_harness(gen, "real")
    fs = load_functions()
    entries = load_entries(gen)
    fstarts = {a for a, _ in fs}
    chosen, infos = pick_functions(img, fs, entries, args.funcs, rng, log)
    items = [(i["addr"], i) for i in chosen]
    # mid-function entry stubs
    stubs = [e for e in entries if e not in fstarts]
    rng.shuffle(stubs)
    n_stub = 0
    for e in stubs:
        if n_stub >= args.stubs:
            break
        fn = next((a for a, sz in fs if a <= e < a + sz), None)
        if fn is None:
            continue
        info = infos.get(fn) or scan_function(img, fn, dict(fs)[fn])
        if info["skip"] or info.get("hw"):
            continue
        items.append((e, info))
        n_stub += 1
    log(f"selected {len(chosen)} functions + {n_stub} mid-function entries")
    jobs = make_cases(items, args.cases, args.seed)
    keep, cres, by_func, stat, reasons = execute(jobs, image_path, exe, "real", log, args.cases)
    mism, cov, funcs_ok, funcs_all = report(keep, cres, "real", log)
    groups = classify_mismatches(mism, log)
    tested = collections.Counter()
    for (j, r), c in zip(keep, cres):
        tested[j[1]] += 1
    log(f"functions with >=1 compared case: {len(tested)} of {len(items)} selected; cases per function min/med/max "
        f"{min(tested.values()) if tested else 0}/{sorted(tested.values())[len(tested) // 2] if tested else 0}/{max(tested.values()) if tested else 0}")
    log(f"mnemonics executed by compared cases: {len(cov)}")
    out = {"cov": dict(cov), "mismatch_funcs": sorted({j[1] for j, _, _, _ in mism}),
           "funcs_compared": sorted(tested), "stat": dict(stat),
           "mismatches": [{"addr": j[1], "case": j[0], "bad": bad[:8], "mn": sorted(r[5])} for j, r, bad, c in mism[:400]]}
    os.makedirs(DT, exist_ok=True)
    json.dump(out, open(os.path.join(DT, "real_report.json"), "w"), indent=1, default=str)
    pickle.dump({"mism": [(j, r, bad) for j, r, bad, c in mism]}, open(os.path.join(DT, "real_mism.pkl"), "wb"))
    return 0


def disasm(img, addr, maxn=40):
    out = []
    for pc in range(addr, addr + 4 * maxn, 4):
        w = struct.unpack_from("<I", img, pc)[0]
        d = R.decode(w)
        extra = ""
        if d[0].startswith("v") or d[0] in ("qmfc2", "qmtc2", "lqc2", "sqc2", "cfc2", "ctc2"):
            extra = f" dest={(w >> 21) & 15:04b} ft={(w >> 16) & 31} fs={(w >> 11) & 31} fd={(w >> 6) & 31}"
        out.append(f"{pc:08x} {w:08x} {d[0]:9s} rs={d[1]:2d} rt={d[2]:2d} rd={d[3]:2d} sa={d[4]:2d} imm={d[5]:04x}{extra}")
        if d[0] == "jr" and d[1] == 31:
            w2 = struct.unpack_from("<I", img, pc + 4)[0]
            d2 = R.decode(w2)
            out.append(f"{pc + 4:08x} {w2:08x} {d2[0]:9s} rs={d2[1]:2d} rt={d2[2]:2d} rd={d2[3]:2d} sa={d2[4]:2d} imm={d2[5]:04x}")
            break
    return out


def cmd_fuzz(args):
    import specii_fuzzgen as G
    log = print
    fz = os.path.join(DT, "fz")
    infos, funcs = G.write_build(fz, args.progs, args.seed)
    gen_dir = os.path.join(fz, "gen")
    t0 = time.time()
    r = subprocess.run([sys.executable, os.path.join(HERE, "recomp_full.py"), "--build", fz, "--out", gen_dir],
                       capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("translation failed: " + r.stdout[-2000:] + r.stderr[-2000:])
    rep = open(os.path.join(gen_dir, "report.txt")).read().splitlines()
    log(f"translated {len(funcs)} synthetic functions in {time.time() - t0:.0f} s: " + "; ".join(rep[1:8]))
    exe = build_harness(gen_dir, "fz")
    image_path = os.path.join(fz, "image.bin")
    img = open(image_path, "rb").read()
    items = [(a, {"fuzz": True, "gp": PTR_LO + 0x800, "ptr": (4, 5, 6, 7), "limit": 20000}) for a in sorted(infos)]
    jobs = make_cases(items, args.cases, args.seed, extra_tries=2)
    keep, cres, by_func, stat, reasons = execute(jobs, image_path, exe, "fz", log, args.cases)
    mism, cov, funcs_ok, funcs_all = report(keep, cres, "fuzz", log)
    # mnemonic coverage of the compared cases
    supported = sorted(set(R.EXEC) | set(R.BRANCHES))
    missing = [m for m in supported if cov.get(m, 0) == 0]
    log(f"mnemonics executed by compared cases: {len(cov)} of {len(supported)} the reference models; never executed: {missing}")
    low = sorted((v, k) for k, v in cov.items() if k in supported)[:15]
    log(f"least executed: {low}")
    groups = classify_mismatches(mism, log, limit=40)
    # disassembly of the first mismatches
    seen = set()
    for j, r, bad, c in mism:
        if j[1] in seen:
            continue
        seen.add(j[1])
        if len(seen) > args.show:
            break
        log(f"--- mismatch program {j[1]:08x} case {j[0]} (flags {j[3]}): " + "; ".join(bad[:4]))
        for ln in disasm(img, j[1]):
            log("    " + ln)
    out = {"cov": dict(cov), "missing": missing, "stat": dict(stat), "compared": len(keep), "mismatch": len(mism),
           "programs": len(infos), "programs_with_case": len(funcs_all)}
    os.makedirs(DT, exist_ok=True)
    json.dump(out, open(os.path.join(DT, "fuzz_report.json"), "w"), indent=1)
    pickle.dump({"mism": [(j, r, bad) for j, r, bad, c in mism]}, open(os.path.join(DT, "fuzz_mism.pkl"), "wb"))
    return 0


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build"); b.add_argument("--gen", required=True); b.add_argument("--tag", required=True)
    r = sub.add_parser("real")
    r.add_argument("--funcs", type=int, default=300); r.add_argument("--cases", type=int, default=8)
    r.add_argument("--stubs", type=int, default=20); r.add_argument("--seed", type=int, default=1)
    f = sub.add_parser("fuzz")
    f.add_argument("--progs", type=int, default=3000); f.add_argument("--cases", type=int, default=4)
    f.add_argument("--seed", type=int, default=1); f.add_argument("--show", type=int, default=8)
    args = ap.parse_args()
    if args.cmd == "fuzz":
        return cmd_fuzz(args)
    if args.cmd == "build":
        return cmd_build(args)
    if args.cmd == "real":
        return cmd_real(args)


if __name__ == "__main__":
    sys.exit(main())
