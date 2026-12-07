#!/usr/bin/env python3
r"""Differential test of tools/recomp_full.py's output (milestone A2).  Build time only.

A reference MIPS interpreter written here from the R5900 manual (independent of the E_* macros of
src/specii/ee_ctx.h) and the translated C run the same random calls of real functions of the Spec II
image; final registers, HI/LO, FPU registers and every byte written to memory must match.

    py -3 tools/specii_xtest.py [--cases N] [--seed S] [--funcs ADDR ...] [--keep] [--interp]

--interp runs every case in the run-time interpreter (src/specii/rt/interp.c: all functions marked
dirty) instead of the translated code, against the same reference.

Steps
  1. builds build/specii/xtest/xtest.exe: src/specii/test/xtest.c + the generated objects, compiled for
     x86-64 Windows (the guest memory map needs low addresses, which a 64-bit process has free; the C is
     the same as the i686 build's) and linked without a CRT;
  2. picks random functions and random register/memory states, runs them in the interpreter (skipping
     cases it cannot run: syscalls, hardware, MMI/VU0, runaway loops);
  3. runs the surviving cases in xtest.exe and compares everything.
The interpreter covers integer, load/store (incl. lwl/lwr/ldl/ldr/swl/swr/sdl/sdr), multiply/divide,
FPU (not sqrt.s/rsqrt.s), branches, calls and indirect jumps.  Guest memory is the image at its addresses
(32 MB, 0x20000 up) with a 64 KB random scratch area at 0x1F00000 and a stack at 0x1F40000.
"""
import argparse
import os
import random
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ee_float  # noqa: E402
from specii_decode import mnemonic  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build", "specii")
LLVM = os.path.join(ROOT, "tools", "llvm", "bin")
M64 = (1 << 64) - 1
M32 = 0xFFFFFFFF
MEM_LO, MEM_HI = 0x20000, 0x2000000
SCRATCH, SCRATCH_N = 0x1F00000, 0x10000
STACK = 0x1F40000
SENTINEL = 0xDEAD0000


class Fault(Exception):
    pass


class Unsupported(Exception):
    pass


def sx32(v):
    v &= M32
    return v - (1 << 32) if v >> 31 else v


def s64(v):
    v &= M64
    return v - (1 << 64) if v >> 63 else v


def xorshift(seed, n):
    """the scratch fill: n bytes from a xorshift32 stream (same code in xtest.c)"""
    x = seed or 1
    out = bytearray()
    for _ in range(n // 4):
        x ^= (x << 13) & M32
        x ^= x >> 17
        x ^= (x << 5) & M32
        out += struct.pack("<I", x)
    return bytes(out)


COV = {}   # mnemonic -> times executed by the interpreter (coverage of the comparison)


class Mem:
    def __init__(self, image, scratch):
        self.img = image
        self.scr = bytearray(scratch)
        self.ov = {}

    def check(self, a, n):
        if a < MEM_LO or a + n > MEM_HI:
            raise Fault(a)

    def rd(self, a, n):
        a &= M32
        self.check(a, n)
        if SCRATCH <= a and a + n <= SCRATCH + SCRATCH_N:
            b = bytearray(self.scr[a - SCRATCH:a - SCRATCH + n])
        else:
            b = bytearray(self.img[a:a + n])
            if a < SCRATCH + SCRATCH_N and a + n > SCRATCH:     # straddles an edge of the scratch area
                for i in range(n):
                    if SCRATCH <= a + i < SCRATCH + SCRATCH_N:
                        b[i] = self.scr[a + i - SCRATCH]
        if self.ov:
            for i in range(n):
                v = self.ov.get(a + i)
                if v is not None:
                    b[i] = v
        return int.from_bytes(b, "little")

    def wr(self, a, n, v):
        a &= M32
        self.check(a, n)
        for i, byte in enumerate(v.to_bytes(n, "little")):
            self.ov[a + i] = byte

    def diff(self):
        out = {}
        for a, v in self.ov.items():
            if SCRATCH <= a < SCRATCH + SCRATCH_N:
                init = self.scr0[a - SCRATCH]
            else:
                init = self.img[a]
            if v != init:
                out[a] = v
        return out


FP_OPS = {"add.s": ee_float.add, "sub.s": ee_float.sub, "mul.s": ee_float.mul, "div.s": ee_float.div}


def fkey(a):
    """order of EE floats: exponent 0 is zero, otherwise sign-magnitude"""
    if not a & 0x7F800000:
        return 0
    return -(a & 0x7FFFFFFF) if a >> 31 else a & 0x7FFFFFFF


def cvtws(a):
    e = (a >> 23) & 0xFF
    if e > 157:       # |x| >= 2^31
        return 0x80000000 if a >> 31 else 0x7FFFFFFF
    if e < 127:
        return 0
    m = (a & 0x7FFFFF) | 0x800000
    sh = e - 150
    v = m << sh if sh >= 0 else m >> -sh
    return (-v if a >> 31 else v) & M32


def _sat_add(a, b, bits, sg): return a + b
MMI_LANE = {
    "paddw": (32, lambda a, b, n, sg: a + b), "paddh": (16, lambda a, b, n, sg: a + b), "paddb": (8, lambda a, b, n, sg: a + b),
    "psubw": (32, lambda a, b, n, sg: a - b), "psubh": (16, lambda a, b, n, sg: a - b), "psubb": (8, lambda a, b, n, sg: a - b),
    "pmaxw": (32, lambda a, b, n, sg: max(sg(a), sg(b))), "pmaxh": (16, lambda a, b, n, sg: max(sg(a), sg(b))),
    "pminh": (16, lambda a, b, n, sg: min(sg(a), sg(b))),
    "pceqb": (8, lambda a, b, n, sg: -1 if a == b else 0), "pceqh": (16, lambda a, b, n, sg: -1 if a == b else 0),
    "pceqw": (32, lambda a, b, n, sg: -1 if a == b else 0),
    "pcgtb": (8, lambda a, b, n, sg: -1 if sg(a) > sg(b) else 0), "pcgth": (16, lambda a, b, n, sg: -1 if sg(a) > sg(b) else 0),
    "pcgtw": (32, lambda a, b, n, sg: -1 if sg(a) > sg(b) else 0),
}
MMI_MISC = {
    "pextlw": ("extl", 32), "pextlh": ("extl", 16), "pextlb": ("extl", 8),
    "pextuw": ("extu", 32), "pextuh": ("extu", 16), "pextub": ("extu", 8),
    "ppacw": ("pack", 32), "ppach": ("pack", 16), "ppacb": ("pack", 8),
    "psllw": ("shl", 32), "psllh": ("shl", 16), "psrlw": ("shr", 32), "psrlh": ("shr", 16),
    "psraw": ("sra", 32), "psrah": ("sra", 16),
    "pcpyld": ("cpyld", 64), "pcpyud": ("cpyud", 64), "pcpyh": ("cpyh", 16),
    "pand": ("and", 64), "por": ("or", 64), "pxor": ("xor", 64), "pnor": ("nor", 64),
}


class Cpu:
    def __init__(self, mem, gpr, f, hi, lo):
        self.m = mem
        self.r = list(gpr[:32])
        self.u = list(gpr[32:64])     # bits 64..127 of each register (MMI, lq/sq)
        self.f = list(f)
        self.hi, self.lo, self.hi1, self.lo1 = hi, lo, 0, 0
        self.facc = 0
        self.cc = 0
        self.steps = 0

    # ---- helpers
    def setr(self, d, v):
        if d:
            self.r[d] = v & M64

    def s32(self, d, v):
        if d:
            self.r[d] = sx32(v) & M64

    def run(self, pc, limit=300000):
        self.r[31] = SENTINEL
        while pc != SENTINEL:
            self.steps += 1
            if self.steps > limit:
                raise Unsupported("steps")
            pc = self.step(pc)

    def fetch(self, pc):
        if pc < MEM_LO or pc + 4 > MEM_HI or pc & 3:
            raise Fault(pc)
        return struct.unpack_from("<I", self.m.img, pc)[0]

    # one instruction (with its delay slot when it branches); returns the next pc
    def step(self, pc):
        w = self.fetch(pc)
        mn = mnemonic(w)
        rs, rt, rd, sa = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        imm = w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        R = self.r
        branch = None   # (taken, target, likely, link)
        if mn in ("beq", "bne", "beql", "bnel"):
            t = (R[rs] == R[rt]) if mn.startswith("beq") else (R[rs] != R[rt])
            branch = (t, pc + 4 + simm * 4, mn.endswith("l"), False)
        elif mn in ("blez", "bgtz", "bltz", "bgez", "blezl", "bgtzl", "bltzl", "bgezl", "bltzal", "bgezal", "bltzall", "bgezall"):
            v = s64(R[rs])
            base = {"blez": "blez", "bgtz": "bgtz", "bltz": "bltz", "bgez": "bgez", "blezl": "blez", "bgtzl": "bgtz",
                    "bltzl": "bltz", "bgezl": "bgez", "bltzal": "bltz", "bgezal": "bgez", "bltzall": "bltz", "bgezall": "bgez"}[mn]
            t = {"blez": v <= 0, "bgtz": v > 0, "bltz": v < 0, "bgez": v >= 0}[base]
            link = "al" in mn
            branch = (t, pc + 4 + simm * 4, mn.endswith("l") and mn not in ("bltzal", "bgezal"), link)
            if link:
                R[31] = (pc + 8) & M64
        elif mn in ("bc1f", "bc1t", "bc1fl", "bc1tl"):
            t = bool(self.cc) == (mn[3] == "t")
            branch = (t, pc + 4 + simm * 4, mn.endswith("l"), False)
        elif mn in ("j", "jal"):
            tgt = ((pc + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            if mn == "jal":
                R[31] = (pc + 8) & M64
            self.slot(pc)
            return tgt
        elif mn == "jr":
            tgt = R[rs] & M32
            if rs == 31 and tgt != SENTINEL and (tgt < 0x100000 or tgt & 3):
                raise Unsupported("jr ra wild")    # translated code treats jr $ra as a return, whatever ra holds
            self.slot(pc)
            return tgt
        elif mn == "jalr":
            tgt = R[rs] & M32
            if rd:
                R[rd] = (pc + 8) & M64
            self.slot(pc)
            return tgt
        elif mn == "break":
            raise Unsupported("break")
        if branch is not None:
            taken, tgt, likely, link = branch
            if taken or not likely:
                self.slot(pc)
            if taken:
                return tgt & M32
            return pc + 8
        self.exec(pc, w, mn, rs, rt, rd, sa, imm, simm)
        return pc + 4

    def slot(self, pc):
        w = self.fetch(pc + 4)
        mn = mnemonic(w)
        if mn in ("beq", "bne", "j", "jal", "jr", "jalr", "break") or mn.startswith("b"):
            raise Unsupported("branch in slot")
        rs, rt, rd, sa = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        imm = w & 0xFFFF
        self.exec(pc + 4, w, mn, rs, rt, rd, sa, imm, imm - 0x10000 if imm & 0x8000 else imm)

    def exec(self, pc, w, mn, rs, rt, rd, sa, imm, simm):
        COV[mn] = COV.get(mn, 0) + 1
        R, m = self.r, self.m
        if w == 0:
            return
        a = (R[rs] + simm) & M32     # effective address of loads and stores
        if mn in ("addu", "add"): self.s32(rd, R[rs] + R[rt])
        elif mn in ("subu", "sub"): self.s32(rd, R[rs] - R[rt])
        elif mn in ("daddu", "dadd"): self.setr(rd, R[rs] + R[rt])
        elif mn in ("dsubu", "dsub"): self.setr(rd, R[rs] - R[rt])
        elif mn == "and": self.setr(rd, R[rs] & R[rt])
        elif mn == "or": self.setr(rd, R[rs] | R[rt])
        elif mn == "xor": self.setr(rd, R[rs] ^ R[rt])
        elif mn == "nor": self.setr(rd, ~(R[rs] | R[rt]))
        elif mn == "slt": self.setr(rd, int(s64(R[rs]) < s64(R[rt])))
        elif mn == "sltu": self.setr(rd, int(R[rs] < R[rt]))
        elif mn in ("addiu", "addi"): self.s32(rt, R[rs] + simm)
        elif mn in ("daddiu", "daddi"): self.setr(rt, R[rs] + simm)
        elif mn == "slti": self.setr(rt, int(s64(R[rs]) < simm))
        elif mn == "sltiu": self.setr(rt, int(R[rs] < (simm & M64)))
        elif mn == "andi": self.setr(rt, R[rs] & imm)
        elif mn == "ori": self.setr(rt, R[rs] | imm)
        elif mn == "xori": self.setr(rt, R[rs] ^ imm)
        elif mn == "lui": self.s32(rt, imm << 16)
        elif mn == "sll": self.s32(rd, (R[rt] & M32) << sa)
        elif mn == "srl": self.s32(rd, (R[rt] & M32) >> sa)
        elif mn == "sra": self.s32(rd, sx32(R[rt]) >> sa)
        elif mn == "sllv": self.s32(rd, (R[rt] & M32) << (R[rs] & 31))
        elif mn == "srlv": self.s32(rd, (R[rt] & M32) >> (R[rs] & 31))
        elif mn == "srav": self.s32(rd, sx32(R[rt]) >> (R[rs] & 31))
        elif mn == "dsll": self.setr(rd, R[rt] << sa)
        elif mn == "dsrl": self.setr(rd, R[rt] >> sa)
        elif mn == "dsra": self.setr(rd, s64(R[rt]) >> sa)
        elif mn == "dsll32": self.setr(rd, R[rt] << (sa + 32))
        elif mn == "dsrl32": self.setr(rd, R[rt] >> (sa + 32))
        elif mn == "dsra32": self.setr(rd, s64(R[rt]) >> (sa + 32))
        elif mn == "dsllv": self.setr(rd, R[rt] << (R[rs] & 63))
        elif mn == "dsrlv": self.setr(rd, R[rt] >> (R[rs] & 63))
        elif mn == "dsrav": self.setr(rd, s64(R[rt]) >> (R[rs] & 63))
        elif mn == "movz":
            if R[rt] == 0: self.setr(rd, R[rs])
        elif mn == "movn":
            if R[rt] != 0: self.setr(rd, R[rs])
        elif mn in ("mfhi", "mflo", "mfhi1", "mflo1"):
            self.setr(rd, {"mfhi": self.hi, "mflo": self.lo, "mfhi1": self.hi1, "mflo1": self.lo1}[mn])
        elif mn in ("mthi", "mtlo", "mthi1", "mtlo1"):
            setattr(self, mn[2:], R[rs])
        elif mn in ("mult", "multu", "mult1", "multu1", "madd", "maddu", "madd1", "maddu1"):
            one = "1" if mn.endswith("1") else ""
            base = mn.rstrip("1")
            uns = base in ("multu", "maddu")
            x, y = (R[rs] & M32, R[rt] & M32) if uns else (sx32(R[rs]), sx32(R[rt]))
            p = x * y
            if base in ("madd", "maddu"):
                acc = ((getattr(self, "hi" + one) & M32) << 32) | (getattr(self, "lo" + one) & M32)
                p += acc if uns else s64(acc)
            p &= M64
            setattr(self, "lo" + one, sx32(p) & M64)
            setattr(self, "hi" + one, sx32(p >> 32) & M64)
            if rd:
                self.setr(rd, getattr(self, "lo" + one))
        elif mn in ("div", "divu", "div1", "divu1"):
            one = "1" if mn.endswith("1") else ""
            uns = mn.startswith("divu")
            x, y = (R[rs] & M32, R[rt] & M32) if uns else (sx32(R[rs]), sx32(R[rt]))
            if y == 0:
                q = M64 if uns else (1 if x < 0 else M64)
                r = sx32(x) & M64 if True else 0
            elif not uns and x == -0x80000000 and y == -1:
                q, r = sx32(x) & M64, 0
            else:
                if uns:
                    q, r = x // y, x % y
                else:
                    q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
                    r = x - q * y
                q, r = sx32(q) & M64, sx32(r) & M64
            setattr(self, "lo" + one, q)
            setattr(self, "hi" + one, r)
        elif mn == "lb": self.setr(rt, sx32_n(m.rd(a, 1), 8))
        elif mn == "lbu": self.setr(rt, m.rd(a, 1))
        elif mn == "lh": self.setr(rt, sx32_n(m.rd(a, 2), 16))
        elif mn == "lhu": self.setr(rt, m.rd(a, 2))
        elif mn == "lw": self.s32(rt, m.rd(a, 4))
        elif mn == "lwu": self.setr(rt, m.rd(a, 4))
        elif mn == "ld": self.setr(rt, m.rd(a, 8))
        elif mn == "sb": m.wr(a, 1, R[rt] & 0xFF)
        elif mn == "sh": m.wr(a, 2, R[rt] & 0xFFFF)
        elif mn == "sw": m.wr(a, 4, R[rt] & M32)
        elif mn == "sd": m.wr(a, 8, R[rt])
        elif mn in ("lwl", "lwr", "swl", "swr", "ldl", "ldr", "sdl", "sdr"):
            self.unaligned(mn, rt, a)
        elif mn == "lwc1": self.f[rt] = m.rd(a, 4)
        elif mn == "swc1": m.wr(a, 4, self.f[rt])
        elif mn in ("sync", "pref", "cache"): pass
        elif mn == "mfc1": self.s32(rt, self.f[rd])
        elif mn == "mtc1": self.f[rd] = R[rt] & M32
        elif mn in FP_OPS: self.f[sa] = FP_OPS[mn](self.f[rd], self.f[rt])
        elif mn == "mov.s": self.f[sa] = self.f[rd]
        elif mn == "abs.s": self.f[sa] = self.f[rd] & 0x7FFFFFFF
        elif mn == "neg.s": self.f[sa] = self.f[rd] ^ 0x80000000
        elif mn == "cvt.s.w": self.f[sa] = ee_float.cvtsw(self.f[rd])
        elif mn == "cvt.w.s": self.f[sa] = cvtws(self.f[rd])
        elif mn == "max.s": self.f[sa] = self.f[rd] if fkey(self.f[rd]) > fkey(self.f[rt]) else self.f[rt]
        elif mn == "min.s": self.f[sa] = self.f[rd] if fkey(self.f[rd]) < fkey(self.f[rt]) else self.f[rt]
        elif mn == "adda.s": self.facc = ee_float.add(self.f[rd], self.f[rt])
        elif mn == "suba.s": self.facc = ee_float.sub(self.f[rd], self.f[rt])
        elif mn == "mula.s": self.facc = ee_float.mul(self.f[rd], self.f[rt])
        elif mn == "madd.s": self.f[sa] = ee_float.add(self.facc, ee_float.mul(self.f[rd], self.f[rt]))
        elif mn == "msub.s": self.f[sa] = ee_float.sub(self.facc, ee_float.mul(self.f[rd], self.f[rt]))
        elif mn == "madda.s": self.facc = ee_float.add(self.facc, ee_float.mul(self.f[rd], self.f[rt]))
        elif mn == "msuba.s": self.facc = ee_float.sub(self.facc, ee_float.mul(self.f[rd], self.f[rt]))
        elif mn == "lq": self.getq(rt, m.rd(a & ~15, 16))
        elif mn == "sq": m.wr(a & ~15, 16, R[rt] | self.u[rt] << 64)
        elif mn in MMI_LANE or mn in MMI_MISC: self.mmi(mn, rs, rt, rd, sa)
        elif mn == "c.f.s": self.cc = 0
        elif mn == "c.eq.s": self.cc = int(fkey(self.f[rd]) == fkey(self.f[rt]))
        elif mn == "c.lt.s": self.cc = int(fkey(self.f[rd]) < fkey(self.f[rt]))
        elif mn == "c.le.s": self.cc = int(fkey(self.f[rd]) <= fkey(self.f[rt]))
        else:
            raise Unsupported(mn)

    def getq(self, d, v):
        if d:
            self.r[d] = v & M64
            self.u[d] = v >> 64

    def q(self, r):
        return self.r[r] | self.u[r] << 64

    def mmi(self, mn, rs, rt, rd, sa):
        """128-bit MMI by lanes, written from the instruction-set manual (an independent route from ee_ctx.h)"""
        A, B = self.q(rs), self.q(rt)
        if mn in MMI_LANE:
            bits, fn = MMI_LANE[mn]
            n = 128 // bits
            msk = (1 << bits) - 1
            sg = lambda x: x - (1 << bits) if x >> (bits - 1) else x
            ln = lambda v: [(v >> (bits * i)) & msk for i in range(n)]
            la, lb = ln(A), ln(B)
            out = [fn(la[i], lb[i], bits, sg) & msk for i in range(n)]
            self.getq(rd, sum(v << (bits * i) for i, v in enumerate(out)))
            return
        kind, bits = MMI_MISC[mn]
        n = 128 // bits
        msk = (1 << bits) - 1
        la = [(A >> (bits * i)) & msk for i in range(n)]
        lb = [(B >> (bits * i)) & msk for i in range(n)]
        if kind == "extl": out = [x for i in range(n // 2) for x in (lb[i], la[i])]
        elif kind == "extu": out = [x for i in range(n // 2) for x in (lb[n // 2 + i], la[n // 2 + i])]
        elif kind == "pack": out = [lb[2 * i] for i in range(n // 2)] + [la[2 * i] for i in range(n // 2)]
        elif kind == "shl": out = [(x << sa) & msk for x in lb]
        elif kind == "shr": out = [x >> sa for x in lb]
        elif kind == "sra": out = [((x - (1 << bits) if x >> (bits - 1) else x) >> sa) & msk for x in lb]
        elif kind == "cpyld": self.getq(rd, (A & M64) << 64 | (B & M64)); return
        elif kind == "cpyud": self.getq(rd, (B >> 64) << 64 | (A >> 64)); return
        elif kind == "cpyh": out = [lb[0]] * 4 + [lb[4]] * 4
        elif kind == "and": self.getq(rd, A & B); return
        elif kind == "or": self.getq(rd, A | B); return
        elif kind == "xor": self.getq(rd, A ^ B); return
        elif kind == "nor": self.getq(rd, ~(A | B) & ((1 << 128) - 1)); return
        self.getq(rd, sum(v << (bits * i) for i, v in enumerate(out)))

    def unaligned(self, mn, rt, a):
        """lwl/lwr/swl/swr/ldl/ldr/sdl/sdr by bytes: the access covers the bytes from `a` to the end of
        (left) or from the start of (right) its aligned word, in a little-endian machine"""
        R, m = self.r, self.m
        n = 4 if mn[1] == "w" else 8
        base = a & ~(n - 1)
        off = a & (n - 1)
        if mn[0] == "l":
            word = m.rd(base, n)
            old = R[rt]
            if mn[2] == "l":     # left: bytes base..a go to the top of the register
                cnt = off + 1
                lo_bits = (n - cnt) * 8
                keep = old & ((1 << lo_bits) - 1)
                new = keep | ((word & ((1 << (cnt * 8)) - 1)) << lo_bits)
            else:                # right: bytes a..end go to the bottom
                cnt = n - off
                new_part = word >> (off * 8)
                if n == 4:
                    if off == 0:
                        self.s32(rt, new_part)
                        return
                    new = (old & M32 & ~((1 << (cnt * 8)) - 1) & M32) | new_part
                    R[rt] = (R[rt] & ~M32 & M64) | new if rt else 0
                    return
                new = (old & ~((1 << (cnt * 8)) - 1)) | new_part
            if n == 4:
                self.s32(rt, new)
            else:
                self.setr(rt, new)
        else:
            word = m.rd(base, n)
            v = R[rt] & ((1 << (n * 8)) - 1)
            if mn[2] == "l":     # store left: the top bytes of the register go to base..a
                cnt = off + 1
                part = v >> ((n - cnt) * 8)
                mask = (1 << (cnt * 8)) - 1
                word = (word & ~mask) | part
            else:                # store right: the low bytes go to a..end
                cnt = n - off
                part = v & ((1 << (cnt * 8)) - 1)
                word = (word & ((1 << (off * 8)) - 1)) | (part << (off * 8))
            m.wr(base, n, word)


def sx32_n(v, bits):
    return (v - (1 << bits) if v >> (bits - 1) else v) & M64


# ---------------------------------------------------------------------------------------- cases
CASE = struct.Struct("<II64Q32IQQ")          # addr, seed, gpr[32], f[32], hi, lo
RES_HEAD = struct.Struct("<II32Q4Q32I4I32Q")   # status, ndiff, gpr[32], hi lo hi1 lo1, f[32], facc, fpcond, pad, pad


def random_state(rng, funcaddr):
    nice = [0x3F800000, 0x40000000, 0xBF800000, 0x3F000000, 0x41200000, 0x00000000, 0x80000000, 0x42C80000, 0x3DCCCCCD, 0xC2480000]
    gpr = [0] * 32
    for r in list(range(2, 28)) + [30]:
        k = rng.random()
        if r in (4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23) and k < 0.6:
            gpr[r] = (SCRATCH + rng.randrange(0, SCRATCH_N - 1024, 16 if rng.random() < 0.9 else 1)) & M32
        elif k < 0.25:
            gpr[r] = rng.randint(0, 40)
        elif k < 0.45:
            gpr[r] = (SCRATCH + rng.randrange(0, SCRATCH_N - 256, 4)) & M32
        elif k < 0.6:
            gpr[r] = rng.getrandbits(32)
        elif k < 0.7:
            gpr[r] = (-rng.randint(1, 100)) & M64
        elif k < 0.85:
            gpr[r] = rng.getrandbits(64)
        else:
            gpr[r] = rng.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, M64, 0xFFFFFFFF80000000])
    gpr += [rng.getrandbits(64) if rng.random() < 0.8 else rng.choice([0, M64, 0x8000000080000000, 0x0001000200030004]) for _ in range(32)]
    gpr[32] = 0
    gpr[29] = STACK
    gpr[28] = 0x73C1F0   # gp
    gpr[31] = SENTINEL
    f = [rng.choice(nice) if rng.random() < 0.7 else rng.getrandbits(32) for _ in range(32)]
    return gpr, f, rng.getrandbits(64), rng.getrandbits(64)


GEN = os.path.join(BUILD, "gen")


def build_harness(log):
    out = os.path.join(BUILD, "xtest")
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, "xtest.exe")
    srcs = [os.path.join(ROOT, "src", "specii", "test", "xtest.c"), os.path.join(ROOT, "src", "specii", "ee_fpu.c"),
            os.path.join(ROOT, "src", "specii", "rt", "interp.c"), os.path.join(GEN, "functable.c")] + sorted(
        os.path.join(GEN, f) for f in os.listdir(GEN) if f.startswith("recomp_") and f.endswith(".c"))
    objdir = os.path.join(out, "obj")
    os.makedirs(objdir, exist_ok=True)
    from concurrent.futures import ThreadPoolExecutor
    errs = []

    def comp(src):
        obj = os.path.join(objdir, os.path.basename(src) + ".o")
        if os.path.exists(obj) and os.path.getmtime(obj) >= max(os.path.getmtime(src), os.path.getmtime(os.path.join(ROOT, "src", "specii", "ee_ctx.h"))):
            return obj
        r = subprocess.run([os.path.join(LLVM, "clang.exe"), "--target=x86_64-pc-windows-msvc", "-fwrapv", "-fno-strict-aliasing",
                            "-ffp-contract=off", "-fno-math-errno", "-O1" if not src.endswith("xtest.c") else "-O0", "-w", f"-I{os.path.join(ROOT, 'src', 'specii')}",
                            "-c", src, "-o", obj], capture_output=True, text=True)
        if r.returncode:
            errs.append(r.stderr[:2000])
        return obj
    t0 = time.time()
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        objs = list(ex.map(comp, srcs))
    if errs:
        log("compile errors:\n" + errs[0])
        return None
    sdk = r"C:\Program Files (x86)\Windows Kits\10\Lib"
    ver = sorted(os.listdir(sdk), reverse=True)[0]
    k32 = os.path.join(sdk, ver, "um", "x64", "kernel32.lib")
    r = subprocess.run([os.path.join(LLVM, "lld-link.exe"), "/nologo", "/machine:x64", "/subsystem:console", "/entry:xtest_main",
                        "/map:" + os.path.join(out, "xtest.map"), "/nodefaultlib", "/dynamicbase", "/highentropyva", "/largeaddressaware", f"/out:{exe}", *objs, k32],
                       capture_output=True, text=True)
    if r.returncode:
        log("link failed:\n" + (r.stderr + r.stdout)[:3000])
        return None
    log(f"harness built in {time.time() - t0:.0f} s")
    return exe


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", type=int, default=2000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--funcs", nargs="*", help="only these function addresses")
    ap.add_argument("--coverage", action="store_true")
    ap.add_argument("--max-show", type=int, default=12)
    ap.add_argument("--interp", action="store_true", help="run the cases in rt/interp.c, not the translation")
    ap.add_argument("--gen", default=None, help="the translation to test (default build/specii/gen; it must be made "
                    "without host overrides: recomp_full.py --host-overrides none --out DIR)")
    args = ap.parse_args()
    global GEN
    if args.gen:
        GEN = args.gen
    log = print
    image = open(os.path.join(BUILD, "image.bin"), "rb").read()
    import csv
    funcs = [int(r["addr"], 16) for r in csv.DictReader(open(os.path.join(BUILD, "functions.csv")))]
    flags = {}
    fp = os.path.join(BUILD, "gen", "flags.csv")
    for r in csv.DictReader(open(fp)):
        flags[int(r["addr"], 16)] = r["flags"].split()
    bad_flags = {"syscall", "cop0", "hwbase", "scratchpad", "vcallms", "vu0", "sync.p"}
    cands = [a for a in funcs if not (set(flags.get(a, [])) & bad_flags)]
    rng = random.Random(args.seed)
    chosen = [int(x, 16) for x in args.funcs] if args.funcs else None
    cases, expect, stats = [], [], {"ok": 0, "fault": 0, "unsupported": 0}
    skip_reason = {}
    t0 = time.time()
    tries = 0
    while len(cases) < args.cases and tries < args.cases * 6:
        tries += 1
        addr = rng.choice(chosen) if chosen else rng.choice(cands)
        seed = rng.getrandbits(32) | 1
        gpr, f, hi, lo = random_state(rng, addr)
        scr = xorshift(seed, SCRATCH_N)
        mem = Mem(image, scr)
        mem.scr0 = scr
        cpu = Cpu(mem, gpr, f, hi, lo)
        try:
            cpu.run(addr)
            status = 0
            stats["ok"] += 1
        except Fault:
            status = 1
            stats["fault"] += 1
        except Unsupported as e:
            stats["unsupported"] += 1
            skip_reason[str(e)] = skip_reason.get(str(e), 0) + 1
            continue
        cases.append((addr, seed, gpr, f, hi, lo))
        expect.append((status, cpu, mem.diff()))
    log(f"interpreter: {len(cases)} cases in {time.time() - t0:.0f} s: {stats}; skipped for: "
        + ", ".join(f"{k} {v}" for k, v in sorted(skip_reason.items(), key=lambda kv: -kv[1])[:10]))
    exe = build_harness(log)
    if not exe:
        return 2
    cpath, rpath = os.path.join(BUILD, "xtest", "cases.bin"), os.path.join(BUILD, "xtest", "results.bin")
    with open(cpath, "wb") as fh:
        fh.write(struct.pack("<I", len(cases)))
        for addr, seed, gpr, f, hi, lo in cases:
            fh.write(CASE.pack(addr, seed, *gpr, *f, hi, lo))
    r = subprocess.run([exe, os.path.join(BUILD, "image.bin"), cpath, rpath] + (["i"] if args.interp else []), capture_output=True, text=True, timeout=1200)
    if r.returncode:
        log(f"xtest.exe exited {r.returncode}: {r.stdout[-500:]} {r.stderr[-500:]}")
        return 2
    data = open(rpath, "rb").read()
    pos = 0
    mism = 0
    shown = 0
    by_status = {}
    for i, (addr, seed, gpr, f, hi, lo) in enumerate(cases):
        st, nd, *rest = RES_HEAD.unpack_from(data, pos)
        pos += RES_HEAD.size
        diffs = {}
        for _ in range(nd):
            a, v = struct.unpack_from("<II", data, pos)
            pos += 8
            diffs[a] = v
        gr = rest[0:32]
        gu = rest[72:104]
        himl = rest[32:36]
        fr = rest[36:68]
        facc, fpcond = rest[68], rest[69]
        status, cpu, mdiff = expect[i]
        by_status[(status, st)] = by_status.get((status, st), 0) + 1
        problems = []
        if status != st and not (status == 1 and st == 3):   # a wild jump: interpreter faults on the fetch, C reports a call miss
            problems.append(f"status interp {status} xtest {st}")
        elif status == 0:
            for r_ in range(32):
                if (cpu.r[r_] & M64) != gr[r_]:
                    problems.append(f"r{r_}: interp {cpu.r[r_] & M64:016X} xtest {gr[r_]:016X}")
            for r_ in range(32):
                if cpu.u[r_] != gu[r_]:
                    problems.append(f"r{r_} upper: interp {cpu.u[r_]:016X} xtest {gu[r_]:016X}")
            for nm, a_, b_ in zip(("hi", "lo", "hi1", "lo1"), (cpu.hi, cpu.lo, cpu.hi1, cpu.lo1), himl):
                if (a_ & M64) != b_:
                    problems.append(f"{nm}: interp {a_ & M64:016X} xtest {b_:016X}")
            for r_ in range(32):
                if cpu.f[r_] != fr[r_]:
                    problems.append(f"f{r_}: interp {cpu.f[r_]:08X} xtest {fr[r_]:08X}")
            if cpu.facc != facc:
                problems.append(f"facc: interp {cpu.facc:08X} xtest {facc:08X}")
            if cpu.cc != fpcond:
                problems.append(f"fpcond: interp {cpu.cc} xtest {fpcond}")
            if nd < 4096 and mdiff != diffs:
                ks = sorted(set(mdiff) ^ set(diffs) | {k for k in mdiff if k in diffs and mdiff[k] != diffs[k]})
                problems.append(f"memory differs at {len(ks)} bytes, first {[hex(k) for k in ks[:4]]}")
        if problems:
            mism += 1
            if shown < args.max_show:
                shown += 1
                log(f"MISMATCH case {i} function {addr:08X} seed {seed}: " + "; ".join(problems[:5]))
    if args.coverage:
        log("mnemonics executed by the interpreter: " + str(len(COV)))
        log("counts: " + ", ".join(f"{k}:{v}" for k, v in sorted(COV.items(), key=lambda kv: kv[1])))
    log(f"compared {len(cases)} cases: {mism} mismatches; (interp status, xtest status) counts {by_status}")
    return 1 if mism else 0


if __name__ == "__main__":
    sys.exit(main())
