#!/usr/bin/env python3
r"""Reference MIPS R5900 interpreter for the differential test of tools/recomp_full.py (build time only).

Written from the R5900 / MIPS III instruction set descriptions (the EE core manual's semantics, as PCSX2's
interpreter implements them) and from the retail EE-float model (tools/ee_float.py, src/game/runtime/
ee_float.c).  It does NOT import recomp_full.py, specii_decode.py, specii_xtest.py or anything that shares
code with the translator: the instruction table, decoder, and every semantic below is written here.

One table (TABLE) serves both the decoder and the fuzz generator's encoder: an entry is
(name, mask, value, free-fields).  Free fields are the operand fields the encoding lets vary.

Scope: integer, 64/128-bit, HI/LO (+HI1/LO1), MMI, FPU (EE non-IEEE), VU0 macro mode (COP2), memory
including the unaligned and quad forms, branches with delay slots and likely forms, jal/jalr.
Not modelled (the case is skipped): syscall, break, traps, COP0, cache ops with effects, vcallms,
accesses outside guest RAM / scratchpad / VU0 data memory, arithmetic overflow exceptions, misaligned
word/half/dword accesses, a `jr $ra` that does not return where the call stack says.
"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ee_float  # noqa: E402  (retail EE float model; independent of the Spec II translator)

M32 = 0xFFFFFFFF
M64 = (1 << 64) - 1
M128 = (1 << 128) - 1

RAM_LO, RAM_HI = 0x20000, 0x2000000
SPAD_BASE, SPAD_SIZE = 0x70000000, 0x4000
VUM_BASE, VUM_SIZE = 0x11004000, 0x1000
SENTINEL = 0xDEAD0000


class Fault(Exception):
    pass


class Unsupported(Exception):
    pass


def sx32(v):
    v &= M32
    return v - (1 << 32) if v & 0x80000000 else v


def sx16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def sx8(v):
    v &= 0xFF
    return v - 0x100 if v & 0x80 else v


def s64(v):
    v &= M64
    return v - (1 << 64) if v >> 63 else v


def u64s32(v):
    """32-bit value, sign extended to 64"""
    return sx32(v) & M64


# ------------------------------------------------------------------------------------------ the table
TABLE = []    # (name, mask, value, free)


def _t(name, mask, value, free):
    TABLE.append((name, mask, value, tuple(free.split()) if isinstance(free, str) else tuple(free)))


def S(name, funct, free):          # SPECIAL
    _t(name, 0xFC00003F, funct, free)


def I(name, opc, free):            # primary opcode
    _t(name, 0xFC000000, opc << 26, free)


def RI(name, rtv, free):           # REGIMM
    _t(name, 0xFC1F0000, (1 << 26) | (rtv << 16), free)


def MM(name, funct, free):         # MMI funct
    _t(name, 0xFC00003F, (28 << 26) | funct, free)


def MMS(name, cls, sa, free):      # MMI0..3 by sa
    _t(name, 0xFC0007FF, (28 << 26) | cls | (sa << 6), free)


def C1(name, rs, free, rt=None):   # COP1 by rs
    if rt is None:
        _t(name, 0xFFE007FF, (0x11 << 26) | (rs << 21), free)
    else:
        _t(name, 0xFFFF0000, (0x11 << 26) | (rs << 21) | (rt << 16), free)


def C1S(name, funct, free):        # COP1.S
    _t(name, 0xFFE0003F, (0x11 << 26) | (16 << 21) | funct, free)


def C1W(name, funct, free):        # COP1.W
    _t(name, 0xFFE0003F, (0x11 << 26) | (20 << 21) | funct, free)


# integer
for n, f in [("add", 0x20), ("addu", 0x21), ("sub", 0x22), ("subu", 0x23), ("and", 0x24), ("or", 0x25), ("xor", 0x26),
             ("nor", 0x27), ("slt", 0x2A), ("sltu", 0x2B), ("dadd", 0x2C), ("daddu", 0x2D), ("dsub", 0x2E), ("dsubu", 0x2F)]:
    S(n, f, "rs rt rd")
S("movz", 0x0A, "rs rt rd"); S("movn", 0x0B, "rs rt rd")
for n, f in [("sll", 0), ("srl", 2), ("sra", 3), ("dsll", 0x38), ("dsrl", 0x3A), ("dsra", 0x3B),
             ("dsll32", 0x3C), ("dsrl32", 0x3E), ("dsra32", 0x3F)]:
    S(n, f, "rt rd sa")
for n, f in [("sllv", 4), ("srlv", 6), ("srav", 7), ("dsllv", 0x14), ("dsrlv", 0x16), ("dsrav", 0x17)]:
    S(n, f, "rs rt rd")
S("jr", 8, "rs"); S("jalr", 9, "rs rd")
S("syscall", 0x0C, "code"); S("break", 0x0D, "code"); S("sync", 0x0F, "sa")
S("mfhi", 0x10, "rd"); S("mthi", 0x11, "rs"); S("mflo", 0x12, "rd"); S("mtlo", 0x13, "rs")
S("mfsa", 0x28, "rd"); S("mtsa", 0x29, "rs")
for n, f in [("mult", 0x18), ("multu", 0x19)]:
    S(n, f, "rs rt rd")
for n, f in [("div", 0x1A), ("divu", 0x1B)]:
    S(n, f, "rs rt")
for n, f in [("tge", 0x30), ("tgeu", 0x31), ("tlt", 0x32), ("tltu", 0x33), ("teq", 0x34), ("tne", 0x36)]:
    S(n, f, "rs rt code")
for n, o in [("j", 2), ("jal", 3)]:
    I(n, o, "tgt")
for n, o in [("beq", 4), ("bne", 5), ("beql", 20), ("bnel", 21)]:
    I(n, o, "rs rt imm")
for n, o in [("blez", 6), ("bgtz", 7), ("blezl", 22), ("bgtzl", 23)]:
    _t(n, 0xFC1F0000, o << 26, "rs imm")
for n, o in [("addi", 8), ("addiu", 9), ("slti", 10), ("sltiu", 11), ("andi", 12), ("ori", 13), ("xori", 14), ("daddi", 24), ("daddiu", 25)]:
    I(n, o, "rs rt imm")
_t("lui", 0xFFE00000, 15 << 26, "rt imm")
for n, r in [("bltz", 0), ("bgez", 1), ("bltzl", 2), ("bgezl", 3), ("bltzal", 16), ("bgezal", 17), ("bltzall", 18), ("bgezall", 19)]:
    RI(n, r, "rs imm")
for n, r in [("tgei", 8), ("tgeiu", 9), ("tlti", 10), ("tltiu", 11), ("teqi", 12), ("tnei", 14)]:
    RI(n, r, "rs imm")
RI("mtsab", 24, "rs imm"); RI("mtsah", 25, "rs imm")
for n, o in [("ldl", 26), ("ldr", 27), ("lq", 30), ("sq", 31), ("lb", 32), ("lh", 33), ("lwl", 34), ("lw", 35), ("lbu", 36), ("lhu", 37),
             ("lwr", 38), ("lwu", 39), ("sb", 40), ("sh", 41), ("swl", 42), ("sw", 43), ("sdl", 44), ("sdr", 45), ("swr", 46),
             ("ld", 55), ("sd", 63), ("lwc1", 49), ("swc1", 57), ("lqc2", 54), ("sqc2", 62)]:
    I(n, o, "rs rt imm")
I("cache", 47, "rs rt imm"); I("pref", 51, "rs rt imm")
# MMI (opcode 28)
for n, f in [("madd", 0), ("maddu", 1), ("mult1", 0x18), ("multu1", 0x19), ("madd1", 0x20), ("maddu1", 0x21)]:
    MM(n, f, "rs rt rd")
for n, f in [("div1", 0x1A), ("divu1", 0x1B)]:
    MM(n, f, "rs rt")
MM("plzcw", 4, "rs rd"); MM("mfhi1", 0x10, "rd"); MM("mthi1", 0x11, "rs"); MM("mflo1", 0x12, "rd"); MM("mtlo1", 0x13, "rs")
_t("pmfhl", 0xFC00003F, (28 << 26) | 0x30, "rd sa"); _t("pmthl", 0xFC00003F, (28 << 26) | 0x31, "rs sa")
for n, f in [("psllh", 0x34), ("psrlh", 0x36), ("psrah", 0x37), ("psllw", 0x3C), ("psrlw", 0x3E), ("psraw", 0x3F)]:
    MM(n, f, "rt rd sa")
MMI0 = {"paddw": 0, "psubw": 1, "pcgtw": 2, "pmaxw": 3, "paddh": 4, "psubh": 5, "pcgth": 6, "pmaxh": 7, "paddb": 8, "psubb": 9, "pcgtb": 10,
        "paddsw": 16, "psubsw": 17, "pextlw": 18, "ppacw": 19, "paddsh": 20, "psubsh": 21, "pextlh": 22, "ppach": 23,
        "paddsb": 24, "psubsb": 25, "pextlb": 26, "ppacb": 27, "pext5": 30, "ppac5": 31}
MMI1 = {"pabsw": 1, "pceqw": 2, "pminw": 3, "padsbh": 4, "pabsh": 5, "pceqh": 6, "pminh": 7, "pceqb": 10,
        "padduw": 16, "psubuw": 17, "pextuw": 18, "padduh": 20, "psubuh": 21, "pextuh": 22, "paddub": 24, "psubub": 25, "pextub": 26, "qfsrv": 27}
MMI2 = {"pmaddw": 0, "psllvw": 2, "psrlvw": 3, "pmsubw": 4, "pmfhi": 8, "pmflo": 9, "pinth": 10, "pmultw": 12, "pdivw": 13, "pcpyld": 14,
        "pmaddh": 16, "phmadh": 17, "pand": 18, "pxor": 19, "pmsubh": 20, "phmsbh": 21, "pexeh": 26, "prevh": 27, "pmulth": 28,
        "pdivbw": 29, "pexew": 30, "prot3w": 31}
MMI3 = {"pmadduw": 0, "psravw": 3, "pmthi": 8, "pmtlo": 9, "pinteh": 10, "pmultuw": 12, "pdivuw": 13, "pcpyud": 14, "por": 18, "pnor": 19,
        "pexch": 26, "pcpyh": 27, "pexcw": 30}
_ONE_SRC = {"pabsw", "pabsh", "pext5", "ppac5", "pexeh", "prevh", "pexew", "prot3w", "pexch", "pcpyh", "pexcw"}  # use rt only (rs = 0)
for cls, tab in ((8, MMI0), (40, MMI1), (9, MMI2), (41, MMI3)):
    for n, sa in tab.items():
        if n in ("pmfhi", "pmflo"):
            fr = "rd"
        elif n in ("pmthi", "pmtlo"):
            fr = "rs"
        elif n in ("pdivw", "pdivuw", "pdivbw"):
            fr = "rs rt"
        elif n in _ONE_SRC:
            fr = "rt rd"
        else:
            fr = "rs rt rd"
        MMS(n, cls, sa, fr)
# COP1
C1("mfc1", 0, "rt rd"); C1("cfc1", 2, "rt rd"); C1("mtc1", 4, "rt rd"); C1("ctc1", 6, "rt rd")
C1("bc1f", 8, "imm", rt=0); C1("bc1t", 8, "imm", rt=1); C1("bc1fl", 8, "imm", rt=2); C1("bc1tl", 8, "imm", rt=3)
for n, f in [("add.s", 0), ("sub.s", 1), ("mul.s", 2), ("div.s", 3), ("max.s", 40), ("min.s", 41), ("madd.s", 28), ("msub.s", 29), ("rsqrt.s", 22)]:
    C1S(n, f, "rt rd sa")
for n, f in [("sqrt.s", 4), ("abs.s", 5), ("mov.s", 6), ("neg.s", 7), ("cvt.w.s", 36)]:
    C1S(n, f, "rd sa") if n in ("abs.s", "mov.s", "neg.s", "cvt.w.s") else C1S(n, f, "rt sa")
for n, f in [("adda.s", 24), ("suba.s", 25), ("mula.s", 26), ("madda.s", 30), ("msuba.s", 31)]:
    C1S(n, f, "rt rd")
for n, f in [("c.f.s", 48), ("c.eq.s", 50), ("c.lt.s", 52), ("c.le.s", 54)]:
    C1S(n, f, "rt rd")
C1W("cvt.s.w", 32, "rd sa")
# COP0 (only to recognise; never executed)
_t("mfc0", 0xFFE007FF, (0x10 << 26) | (0 << 21), "rt rd"); _t("mtc0", 0xFFE007FF, (0x10 << 26) | (4 << 21), "rt rd")
# COP2
_t("qmfc2", 0xFFE007FE, (0x12 << 26) | (1 << 21), "rt rd"); _t("cfc2", 0xFFE007FE, (0x12 << 26) | (2 << 21), "rt rd")
_t("qmtc2", 0xFFE007FE, (0x12 << 26) | (5 << 21), "rt rd"); _t("ctc2", 0xFFE007FE, (0x12 << 26) | (6 << 21), "rt rd")
for n, rt in [("bc2f", 0), ("bc2t", 1), ("bc2fl", 2), ("bc2tl", 3)]:
    _t(n, 0xFFFF0000, (0x12 << 26) | (8 << 21) | (rt << 16), "imm")
# COP2 macro: bit 25 set; funct in 5:0, dest 24:21, ft 20:16, fs 15:11, fd 10:6
VU1 = {}
for k, base in enumerate(["vadd", "vsub", "vmadd", "vmsub", "vmax", "vmini"]):
    for b, c in enumerate("xyzw"):
        VU1[0x00 + k * 4 + b] = f"{base}{c}"
for b, c in enumerate("xyzw"):
    VU1[0x18 + b] = f"vmul{c}"
VU1.update({0x1C: "vmulq", 0x1D: "vmaxi", 0x1E: "vmuli", 0x1F: "vminii", 0x20: "vaddq", 0x21: "vmaddq", 0x22: "vaddi", 0x23: "vmaddi",
            0x24: "vsubq", 0x25: "vmsubq", 0x26: "vsubi", 0x27: "vmsubi", 0x28: "vadd", 0x29: "vmadd", 0x2A: "vmul", 0x2B: "vmax",
            0x2C: "vsub", 0x2D: "vmsub", 0x2E: "vopmsub", 0x2F: "vmini", 0x30: "viadd", 0x31: "visub", 0x32: "viaddi", 0x34: "viand",
            0x35: "vior", 0x38: "vcallms", 0x39: "vcallmsr"})
for f, n in VU1.items():
    if n in ("viadd", "visub", "viand", "vior"):
        _t(n, 0xFE00003F, (0x12 << 26) | (1 << 25) | f, "rt rd sa")        # vi regs in ft, fs, fd fields
    elif n == "viaddi":
        _t(n, 0xFE00003F, (0x12 << 26) | (1 << 25) | f, "rt rd sa")
    elif n in ("vcallms",):
        _t(n, 0xFE00003F, (0x12 << 26) | (1 << 25) | f, "imm15")
    elif n == "vcallmsr":
        _t(n, 0xFE00003F, (0x12 << 26) | (1 << 25) | f, "")
    else:
        _t(n, 0xFE00003F, (0x12 << 26) | (1 << 25) | f, "dest rt rd sa")
VU2 = {}
for b, c in enumerate("xyzw"):
    VU2[0x00 + b] = f"vadda{c}"; VU2[0x04 + b] = f"vsuba{c}"; VU2[0x08 + b] = f"vmadda{c}"; VU2[0x0C + b] = f"vmsuba{c}"
    VU2[0x18 + b] = f"vmula{c}"
for b, sc in enumerate(("0", "4", "12", "15")):
    VU2[0x10 + b] = f"vitof{sc}"; VU2[0x14 + b] = f"vftoi{sc}"
VU2.update({0x1C: "vmulaq", 0x1D: "vabs", 0x1E: "vmulai", 0x1F: "vclipw", 0x20: "vaddaq", 0x21: "vmaddaq", 0x22: "vaddai", 0x23: "vmaddai",
            0x24: "vsubaq", 0x25: "vmsubaq", 0x26: "vsubai", 0x27: "vmsubai", 0x28: "vadda", 0x29: "vmadda", 0x2A: "vmula", 0x2C: "vsuba",
            0x2D: "vmsuba", 0x2E: "vopmula", 0x2F: "vnop", 0x30: "vmove", 0x31: "vmr32", 0x34: "vlqi", 0x35: "vsqi", 0x36: "vlqd",
            0x37: "vsqd", 0x38: "vdiv", 0x39: "vsqrt", 0x3A: "vrsqrt", 0x3B: "vwaitq", 0x3C: "vmtir", 0x3D: "vmfir", 0x3E: "vilwr",
            0x3F: "viswr", 0x40: "vrnext", 0x41: "vrget", 0x42: "vrinit", 0x43: "vrxor"})
for idx, n in VU2.items():
    f = 0x3C | (idx & 3)
    sa = idx >> 2
    fixed = (0x12 << 26) | (1 << 25) | f | (sa << 6)
    if n == "vnop" or n == "vwaitq":
        _t(n, 0xFFFFFFFF, fixed, "")
    elif n in ("vdiv", "vrsqrt"):
        _t(n, 0xFE0007FF, fixed, "rt rd ftf fsf")
    elif n == "vsqrt":
        _t(n, 0xFE0007FF, fixed, "rt ftf")
    elif n in ("vmtir",):
        _t(n, 0xFE0007FF, fixed, "rt rd fsf")
    elif n == "vilwr" or n == "viswr":
        _t(n, 0xFE0007FF, fixed, "dest rt rd")
    elif n in ("vrinit", "vrxor"):
        _t(n, 0xFE0007FF, fixed, "rd fsf")
    elif n in ("vrget", "vrnext"):
        _t(n, 0xFE0007FF, fixed, "dest rt")
    elif n == "vmfir":
        _t(n, 0xFE0007FF, fixed, "dest rt rd")
    elif n == "vclipw":
        _t(n, 0xFE0007FF, fixed, "rt rd")      # dest bits are xyz
    else:
        _t(n, 0xFE0007FF, fixed, "dest rt rd")

_BYNAME = {t[0]: t for t in TABLE}


def build_decoder():
    """index by the primary opcode (and a few secondary fields) for speed: a list of candidates"""
    by_op = {}
    for t in TABLE:
        by_op.setdefault(t[2] >> 26, []).append(t)
    return by_op


_BY_OP = build_decoder()
_CACHE = {}


def decode(w):
    """-> (name, rs, rt, rd, sa, imm, tgt) or ('unknown', ...)"""
    d = _CACHE.get(w)
    if d is not None:
        return d
    name = "unknown"
    for t in _BY_OP.get(w >> 26, ()):
        if (w & t[1]) == t[2]:
            name = t[0]
            break
    d = (name, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31, w & 0xFFFF, w & 0x3FFFFFF, w)
    _CACHE[w] = d
    return d


def encode(name, **kw):
    """encode an instruction; kw gives field values (rs rt rd sa imm tgt dest ftf fsf code imm15)"""
    n, mask, val, free = _BYNAME[name]
    w = val
    for k, v in kw.items():
        if k == "rs": w |= (v & 31) << 21
        elif k == "rt": w |= (v & 31) << 16
        elif k == "rd": w |= (v & 31) << 11
        elif k == "sa": w |= (v & 31) << 6
        elif k == "imm": w |= v & 0xFFFF
        elif k == "tgt": w |= v & 0x3FFFFFF
        elif k == "dest": w |= (v & 15) << 21
        elif k == "ftf": w |= (v & 3) << 23
        elif k == "fsf": w |= (v & 3) << 21
        elif k == "code": w |= (v & 0xFFFFF) << 6
        elif k == "imm15": w |= (v & 0x7FFF) << 6
        else:
            raise KeyError(k)
    return w


# ------------------------------------------------------------------------------------------ memory
class Mem:
    """guest memory: RAM (a mutable copy of the image), scratchpad, VU0 data memory.  Stores are logged
    so the case's changes can be listed and undone."""

    def __init__(self, image):
        self.ram = bytearray(image[:RAM_HI])
        self.spad = bytearray(SPAD_SIZE)
        self.vum = bytearray(VUM_SIZE)
        self.log = []          # (addr, oldbytes)
        self.logging = False
        self.vum_ok = True
        self.spad_ok = True
        self.low = False       # a data access below 0x400000 happened (the i686 harness cannot map that range)

    def region(self, a, n):
        if RAM_LO <= a and a + n <= RAM_HI:
            if a < 0x400000:
                self.low = True
            return self.ram, a
        if self.spad_ok and SPAD_BASE <= a and a + n <= SPAD_BASE + SPAD_SIZE:
            return self.spad, a - SPAD_BASE
        if self.vum_ok and VUM_BASE <= a and a + n <= VUM_BASE + VUM_SIZE:
            return self.vum, a - VUM_BASE
        raise Fault(a)

    def rd(self, a, n):
        a &= M32
        buf, o = self.region(a, n)
        return int.from_bytes(buf[o:o + n], "little")

    def wr(self, a, n, v):
        a &= M32
        buf, o = self.region(a, n)
        if self.logging:
            self.log.append((buf, o, bytes(buf[o:o + n])))
        buf[o:o + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")

    def fetch(self, pc):
        if pc & 3 or not (RAM_LO <= pc and pc + 4 <= RAM_HI):
            raise Fault(pc)
        return struct.unpack_from("<I", self.code, pc)[0]

    def diff_and_undo(self):
        """-> {addr: byte} of bytes whose final value differs from their value at the first logged store; undone"""
        first = {}
        for buf, o, old in self.log:
            for i, b in enumerate(old):
                key = (id(buf), o + i)
                if key not in first:
                    first[key] = (buf, o + i, b)
        out = {}
        base = {id(self.ram): 0, id(self.spad): SPAD_BASE, id(self.vum): VUM_BASE}
        for key, (buf, idx, b) in first.items():
            if buf[idx] != b:
                out[base[id(buf)] + idx] = buf[idx]
        for buf, o, old in reversed(self.log):
            buf[o:o + len(old)] = old
        self.log = []
        return out


# ------------------------------------------------------------------------------------------ helpers
def lanes(v, bits):
    m = (1 << bits) - 1
    return [(v >> (bits * i)) & m for i in range(128 // bits)]


def pack(ls, bits):
    m = (1 << bits) - 1
    v = 0
    for i, x in enumerate(ls):
        v |= (x & m) << (bits * i)
    return v


def slane(x, bits):
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >> (bits - 1) else x


def fkey(a):
    """order of EE floats: exponent 0 is zero, otherwise sign-magnitude"""
    if not a & 0x7F800000:
        return 0
    return -(a & 0x7FFFFFFF) if a >> 31 else a & 0x7FFFFFFF


def ee_cvt_w_s(a):
    e = (a >> 23) & 0xFF
    sign = a >> 31
    if e >= 158:                              # |x| >= 2^31 saturates
        return 0x80000000 if sign else 0x7FFFFFFF
    if e < 127:
        return 0
    m = (a & 0x7FFFFF) | 0x800000
    sh = e - 150
    v = m << sh if sh >= 0 else m >> -sh
    return (-v if sign else v) & M32


def ee_sqrt(x):
    """sqrt.s: the root of |x|; the SRT recurrence of the retail model (ee_float.c gt4_ee_sqrt)"""
    x &= 0x7FFFFFFF
    if not x & 0x7F800000:
        return 0

    def sel(s, c):
        t = sx32(((s & ~0xFFFFFF & M32) + c) | (s & 0xFFFFFF))
        return 1 if t >= (1 << 23) else (-1 if t < -(1 << 24) else 0)
    cs = (((x & 0x7FFFFF) | 0x800000) << 1) & M32
    cc = 0
    q = 0
    if not x & 0x800000:
        cs = (cs << 1) & M32
    qb = 1
    for i in range(25):
        adjust = (q + qb * (1 << (24 - i))) & M32
        q = (q + qb * (1 << (25 - i))) & M32
        add = (~adjust & M32) if qb > 0 else (adjust if qb < 0 else 0)
        if qb > 0:
            cc = (cc + 1) & M32
        u = cs ^ cc
        lo = u ^ add
        hi = (((cs & cc) | (u & add)) << 1) & M32
        qb = sel(lo, hi) if qb else sel(cs, cc)
        cs = (lo << 1) & M32
        cc = (hi << 1) & M32
    e = ((x >> 23) + 127) >> 1
    return ((q >> 2) & 0x7FFFFF) | (e << 23)


def f2b(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def b2f(b):
    return struct.unpack("<f", struct.pack("<I", b & M32))[0]


def vfloat_ok(b):
    """A VU0 operand the reference models: a normal finite float or zero (the host-float model of the translation)"""
    e = (b >> 23) & 0xFF
    return e != 255 and (e != 0 or (b & 0x7FFFFF) == 0)


def fl_round(x):
    """a Python float result rounded to single precision (nearest).  A result the VU model does not cover
    (overflow, infinity, NaN, a denormal) skips the case: the translation uses host floats there, the hardware
    flushes / clamps, and the reference is not the place to decide that."""
    try:
        b = f2b(x)
    except OverflowError:
        raise Unsupported("vu overflow")
    e = (b >> 23) & 0xFF
    if e == 255:
        raise Unsupported("vu inf/nan")
    if e == 0 and (b & 0x7FFFFF):
        raise Unsupported("vu denormal result")
    return b


def vchk(*bits):
    for b in bits:
        if not vfloat_ok(b):
            raise Unsupported("vu special operand")
    return bits[0] if len(bits) == 1 else bits


# ------------------------------------------------------------------------------------------ the CPU
class Cpu:
    def __init__(self, mem):
        self.m = mem
        self.r = [0] * 32       # low 64 bits
        self.u = [0] * 32       # high 64 bits
        self.f = [0] * 32
        self.facc = 0
        self.fcr31 = 0          # bit 23 is the C flag
        self.hi = self.lo = self.hi1 = self.lo1 = 0
        self.sa = 0             # shift amount register, in bits
        self.vf = [[0, 0, 0, 0] for _ in range(32)]   # raw float bits
        self.vf[0] = [0, 0, 0, 0x3F800000]
        self.vacc = [0, 0, 0, 0]
        self.vq = 0
        self.vi_i = 0
        self.vr = 0x3F800000
        self.vi = [0] * 32
        self.steps = 0
        self.cov = collections.Counter()
        self.calls = []         # expected return addresses
        self.pc = 0

    # ---- register helpers
    def wr(self, d, v):
        if d:
            self.r[d] = v & M64

    def wr32(self, d, v):
        if d:
            self.r[d] = sx32(v) & M64

    def q(self, i):
        return self.r[i] | (self.u[i] << 64)

    def wq(self, d, v):
        if d:
            self.r[d] = v & M64
            self.u[d] = (v >> 64) & M64

    def run(self, pc, limit=400000):
        self.r[31] = SENTINEL
        self.pc = pc
        self.calls = [SENTINEL]
        while self.pc != SENTINEL:
            self.steps += 1
            if self.steps > limit:
                raise Unsupported("steps")
            self.step()

    # ---- one instruction, with its delay slot when it branches
    def step(self):
        pc = self.pc
        w = self.m.fetch(pc)
        d = decode(w)
        name = d[0]
        self.cov[name] += 1
        h = BRANCHES.get(name)
        if h is None:
            self.exec(d, pc)
            self.pc = (pc + 4) & M32
            return
        taken, target, link, likely = h(self, d, pc)
        if link is not None:
            self.wr(link[0], link[1])
        slot = decode(self.m.fetch((pc + 4) & M32))
        if likely and not taken:
            self.pc = (pc + 8) & M32
            return
        if slot[0] in BRANCHES:
            raise Unsupported("branch in delay slot")
        if slot[0] in ("syscall", "break"):
            raise Unsupported("syscall in slot")
        # a jr/jalr reads its register before the slot runs (target computed already)
        self.cov[slot[0]] += 1
        self.exec(slot, (pc + 4) & M32)
        if name in ("jal", "jalr") or (taken and name in ("bltzal", "bgezal", "bltzall", "bgezall")):
            self.calls.append((pc + 8) & M32)
        if name == "jr" and d[1] == 31:
            expect = self.calls.pop() if self.calls else None
            if target != expect:
                raise Unsupported("return address mismatch")
        elif name == "jr":
            pass
        if taken:
            self.pc = target & M32
        else:
            self.pc = (pc + 8) & M32

    # ------------------------------------------------------------------ exec
    def exec(self, d, pc):
        name, rs, rt, rd, sa, imm, tgt, w = d
        fn = EXEC.get(name)
        if fn is None:
            raise Unsupported("op " + name)
        fn(self, rs, rt, rd, sa, imm, w, pc)


def _ea(c, rs, imm):
    return (c.r[rs] + sx16(imm)) & M32


def _need_align(a, n):
    if a & (n - 1):
        raise Unsupported("misaligned access")


EXEC = {}
BRANCHES = {}


def op(*names):
    def deco(f):
        for n in names:
            EXEC[n] = f
        return f
    return deco


# ---- branches: (taken, target, link, likely)
def _br(name, cond, likely=False, link=False):
    def f(c, d, pc):
        rs, rt, imm = d[1], d[2], d[5]
        t = (pc + 4 + (sx16(imm) << 2)) & M32
        return cond(c, rs, rt), t, ((31, (pc + 8) & M32) if link else None), likely
    BRANCHES[name] = f


_br("beq", lambda c, s, t: c.r[s] == c.r[t]); _br("beql", lambda c, s, t: c.r[s] == c.r[t], True)
_br("bne", lambda c, s, t: c.r[s] != c.r[t]); _br("bnel", lambda c, s, t: c.r[s] != c.r[t], True)
_br("blez", lambda c, s, t: s64(c.r[s]) <= 0); _br("blezl", lambda c, s, t: s64(c.r[s]) <= 0, True)
_br("bgtz", lambda c, s, t: s64(c.r[s]) > 0); _br("bgtzl", lambda c, s, t: s64(c.r[s]) > 0, True)
_br("bltz", lambda c, s, t: s64(c.r[s]) < 0); _br("bltzl", lambda c, s, t: s64(c.r[s]) < 0, True)
_br("bgez", lambda c, s, t: s64(c.r[s]) >= 0); _br("bgezl", lambda c, s, t: s64(c.r[s]) >= 0, True)
_br("bltzal", lambda c, s, t: s64(c.r[s]) < 0, False, True); _br("bgezal", lambda c, s, t: s64(c.r[s]) >= 0, False, True)
_br("bltzall", lambda c, s, t: s64(c.r[s]) < 0, True, True); _br("bgezall", lambda c, s, t: s64(c.r[s]) >= 0, True, True)
_br("bc1f", lambda c, s, t: not (c.fcr31 >> 23) & 1); _br("bc1t", lambda c, s, t: (c.fcr31 >> 23) & 1 == 1)
_br("bc1fl", lambda c, s, t: not (c.fcr31 >> 23) & 1, True); _br("bc1tl", lambda c, s, t: (c.fcr31 >> 23) & 1 == 1, True)
# bc2x: the VU0 is never busy (micro calls are synchronous in the translation)
_br("bc2f", lambda c, s, t: True); _br("bc2t", lambda c, s, t: False)
_br("bc2fl", lambda c, s, t: True, True); _br("bc2tl", lambda c, s, t: False, True)


def _j(c, d, pc):
    return True, ((pc + 4) & 0xF0000000) | (d[6] << 2), None, False


def _jal(c, d, pc):
    return True, ((pc + 4) & 0xF0000000) | (d[6] << 2), (31, (pc + 8) & M32), False


def _jr(c, d, pc):
    return True, c.r[d[1]] & M32, None, False


def _jalr(c, d, pc):
    t = c.r[d[1]] & M32
    return True, t, (d[3], (pc + 8) & M32) if d[3] else None, False


BRANCHES["j"] = _j; BRANCHES["jal"] = _jal; BRANCHES["jr"] = _jr; BRANCHES["jalr"] = _jalr


# ---- integer
def _r3(name, fn, wide=False):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        c.wr(rd, fn(c.r[rs], c.r[rt])) if wide else c.wr32(rd, fn(c.r[rs] & M32, c.r[rt] & M32))
    EXEC[name] = f


_r3("addu", lambda a, b: a + b); _r3("subu", lambda a, b: a - b)
_r3("add", lambda a, b: a + b); _r3("sub", lambda a, b: a - b)
_r3("daddu", lambda a, b: a + b, True); _r3("dsubu", lambda a, b: a - b, True)
_r3("dadd", lambda a, b: a + b, True); _r3("dsub", lambda a, b: a - b, True)
_r3("and", lambda a, b: a & b, True); _r3("or", lambda a, b: a | b, True); _r3("xor", lambda a, b: a ^ b, True)
_r3("nor", lambda a, b: ~(a | b), True)


@op("add")
def _add(c, rs, rt, rd, sa, imm, w, pc):
    a, b = sx32(c.r[rs]), sx32(c.r[rt])
    if not -(1 << 31) <= a + b < (1 << 31):
        raise Unsupported("overflow trap")
    c.wr32(rd, a + b)


@op("sub")
def _sub(c, rs, rt, rd, sa, imm, w, pc):
    a, b = sx32(c.r[rs]), sx32(c.r[rt])
    if not -(1 << 31) <= a - b < (1 << 31):
        raise Unsupported("overflow trap")
    c.wr32(rd, a - b)


@op("dadd")
def _dadd(c, rs, rt, rd, sa, imm, w, pc):
    a, b = s64(c.r[rs]), s64(c.r[rt])
    if not -(1 << 63) <= a + b < (1 << 63):
        raise Unsupported("overflow trap")
    c.wr(rd, a + b)


@op("dsub")
def _dsub(c, rs, rt, rd, sa, imm, w, pc):
    a, b = s64(c.r[rs]), s64(c.r[rt])
    if not -(1 << 63) <= a - b < (1 << 63):
        raise Unsupported("overflow trap")
    c.wr(rd, a - b)


@op("slt")
def _slt(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, 1 if s64(c.r[rs]) < s64(c.r[rt]) else 0)


@op("sltu")
def _sltu(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, 1 if c.r[rs] < c.r[rt] else 0)


@op("movz")
def _movz(c, rs, rt, rd, sa, imm, w, pc):
    if c.r[rt] == 0:
        c.wr(rd, c.r[rs])


@op("movn")
def _movn(c, rs, rt, rd, sa, imm, w, pc):
    if c.r[rt] != 0:
        c.wr(rd, c.r[rs])


@op("addiu")
def _addiu(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rt, (c.r[rs] & M32) + sx16(imm))


@op("addi")
def _addi(c, rs, rt, rd, sa, imm, w, pc):
    v = sx32(c.r[rs]) + sx16(imm)
    if not -(1 << 31) <= v < (1 << 31):
        raise Unsupported("overflow trap")
    c.wr32(rt, v)


@op("daddiu")
def _daddiu(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, c.r[rs] + sx16(imm))


@op("daddi")
def _daddi(c, rs, rt, rd, sa, imm, w, pc):
    v = s64(c.r[rs]) + sx16(imm)
    if not -(1 << 63) <= v < (1 << 63):
        raise Unsupported("overflow trap")
    c.wr(rt, v)


@op("slti")
def _slti(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, 1 if s64(c.r[rs]) < sx16(imm) else 0)


@op("sltiu")
def _sltiu(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, 1 if c.r[rs] < (sx16(imm) & M64) else 0)


@op("andi")
def _andi(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, c.r[rs] & imm)


@op("ori")
def _ori(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, c.r[rs] | imm)


@op("xori")
def _xori(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rt, c.r[rs] ^ imm)


@op("lui")
def _lui(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rt, imm << 16)


@op("sll")
def _sll(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, (c.r[rt] & M32) << sa)


@op("srl")
def _srl(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, (c.r[rt] & M32) >> sa)


@op("sra")
def _sra(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, sx32(c.r[rt]) >> sa)


@op("sllv")
def _sllv(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, (c.r[rt] & M32) << (c.r[rs] & 31))


@op("srlv")
def _srlv(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, (c.r[rt] & M32) >> (c.r[rs] & 31))


@op("srav")
def _srav(c, rs, rt, rd, sa, imm, w, pc):
    c.wr32(rd, sx32(c.r[rt]) >> (c.r[rs] & 31))


@op("dsll")
def _dsll(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] << sa)


@op("dsrl")
def _dsrl(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] >> sa)


@op("dsra")
def _dsra(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, s64(c.r[rt]) >> sa)


@op("dsll32")
def _dsll32(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] << (sa + 32))


@op("dsrl32")
def _dsrl32(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] >> (sa + 32))


@op("dsra32")
def _dsra32(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, s64(c.r[rt]) >> (sa + 32))


@op("dsllv")
def _dsllv(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] << (c.r[rs] & 63))


@op("dsrlv")
def _dsrlv(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, c.r[rt] >> (c.r[rs] & 63))


@op("dsrav")
def _dsrav(c, rs, rt, rd, sa, imm, w, pc):
    c.wr(rd, s64(c.r[rt]) >> (c.r[rs] & 63))


EXEC["sync"] = lambda c, *a: None
EXEC["pref"] = lambda c, *a: None
EXEC["cache"] = lambda c, *a: None


@op("mfhi")
def _mfhi(c, rs, rt, rd, sa, imm, w, pc): c.wr(rd, c.hi)


@op("mflo")
def _mflo(c, rs, rt, rd, sa, imm, w, pc): c.wr(rd, c.lo)


@op("mfhi1")
def _mfhi1(c, rs, rt, rd, sa, imm, w, pc): c.wr(rd, c.hi1)


@op("mflo1")
def _mflo1(c, rs, rt, rd, sa, imm, w, pc): c.wr(rd, c.lo1)


@op("mthi")
def _mthi(c, rs, rt, rd, sa, imm, w, pc): c.hi = c.r[rs]


@op("mtlo")
def _mtlo(c, rs, rt, rd, sa, imm, w, pc): c.lo = c.r[rs]


@op("mthi1")
def _mthi1(c, rs, rt, rd, sa, imm, w, pc): c.hi1 = c.r[rs]


@op("mtlo1")
def _mtlo1(c, rs, rt, rd, sa, imm, w, pc): c.lo1 = c.r[rs]


@op("mfsa")
def _mfsa(c, rs, rt, rd, sa, imm, w, pc): c.wr(rd, c.sa)


@op("mtsa")
def _mtsa(c, rs, rt, rd, sa, imm, w, pc): c.sa = c.r[rs] & 127


@op("mtsab")
def _mtsab(c, rs, rt, rd, sa, imm, w, pc): c.sa = (((c.r[rs] & 15) ^ (imm & 15)) << 3)


@op("mtsah")
def _mtsah(c, rs, rt, rd, sa, imm, w, pc): c.sa = (((c.r[rs] & 7) ^ (imm & 7)) << 4)


def _setmul(c, rd, hi_attr, lo_attr, v64, acc):
    """HI:LO <- the 64-bit value (each half sign extended); rd <- LO"""
    lo = sx32(v64) & M64
    hi = sx32(v64 >> 32) & M64
    setattr(c, lo_attr, lo)
    setattr(c, hi_attr, hi)
    c.wr(rd, lo)


def _mul_like(name, hi_a, lo_a, signed, accum):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a = c.r[rs] & M32
        b = c.r[rt] & M32
        if signed:
            a, b = sx32(a), sx32(b)
        p = a * b
        if accum:
            p += ((getattr(c, hi_a) & M32) << 32) | (getattr(c, lo_a) & M32)
        _setmul(c, rd, hi_a, lo_a, p & M64, accum)
    EXEC[name] = f


for _n, _s, _a in (("mult", True, False), ("multu", False, False), ("madd", True, True), ("maddu", False, True)):
    _mul_like(_n, "hi", "lo", _s, _a)
    _mul_like(_n + "1", "hi1", "lo1", _s, _a)


def _div_like(name, hi_a, lo_a, signed):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a = c.r[rs] & M32
        b = c.r[rt] & M32
        if signed:
            a, b = sx32(a), sx32(b)
            if b == 0:
                q, r = (1 if a < 0 else -1), a
            elif a == -(1 << 31) and b == -1:
                q, r = -(1 << 31), 0
            else:
                q = abs(a) // abs(b)
                q = -q if (a < 0) != (b < 0) else q
                r = a - q * b
        else:
            if b == 0:
                q, r = -1, a
            else:
                q, r = a // b, a % b
        setattr(c, lo_a, sx32(q) & M64)
        setattr(c, hi_a, sx32(r) & M64)
    EXEC[name] = f


_div_like("div", "hi", "lo", True); _div_like("divu", "hi", "lo", False)
_div_like("div1", "hi1", "lo1", True); _div_like("divu1", "hi1", "lo1", False)


# ---- memory
@op("lb")
def _lb(c, rs, rt, rd, sa, imm, w, pc): c.wr(rt, sx8(c.m.rd(_ea(c, rs, imm), 1)))


@op("lbu")
def _lbu(c, rs, rt, rd, sa, imm, w, pc): c.wr(rt, c.m.rd(_ea(c, rs, imm), 1))


@op("lh")
def _lh(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 2); c.wr(rt, sx16(c.m.rd(a, 2)))


@op("lhu")
def _lhu(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 2); c.wr(rt, c.m.rd(a, 2))


@op("lw")
def _lw(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 4); c.wr32(rt, c.m.rd(a, 4))


@op("lwu")
def _lwu(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 4); c.wr(rt, c.m.rd(a, 4))


@op("ld")
def _ld(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 8); c.wr(rt, c.m.rd(a, 8))


@op("lq")
def _lq(c, rs, rt, rd, sa, imm, w, pc): c.wq(rt, c.m.rd(_ea(c, rs, imm) & ~15, 16))


@op("sb")
def _sb(c, rs, rt, rd, sa, imm, w, pc): c.m.wr(_ea(c, rs, imm), 1, c.r[rt])


@op("sh")
def _sh(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 2); c.m.wr(a, 2, c.r[rt])


@op("sw")
def _sw(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 4); c.m.wr(a, 4, c.r[rt])


@op("sd")
def _sd(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 8); c.m.wr(a, 8, c.r[rt])


@op("sq")
def _sq(c, rs, rt, rd, sa, imm, w, pc): c.m.wr(_ea(c, rs, imm) & ~15, 16, c.q(rt))


@op("lwc1")
def _lwc1(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 4); c.f[rt] = c.m.rd(a, 4)


@op("swc1")
def _swc1(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm); _need_align(a, 4); c.m.wr(a, 4, c.f[rt])


@op("lqc2")
def _lqc2(c, rs, rt, rd, sa, imm, w, pc):
    v = c.m.rd(_ea(c, rs, imm) & ~15, 16)
    if rt:
        c.vf[rt] = [(v >> (32 * i)) & M32 for i in range(4)]


@op("sqc2")
def _sqc2(c, rs, rt, rd, sa, imm, w, pc):
    c.m.wr(_ea(c, rs, imm) & ~15, 16, pack(c.vf[rt], 32))


# unaligned: little endian, as the EE (PCSX2) does them
@op("lwl")
def _lwl(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 3
    mem = c.m.rd(a & ~3, 4)
    old = c.r[rt] & M32
    v = ((old & (0x00FFFFFF >> (8 * k))) | (mem << (24 - 8 * k))) & M32
    c.wr32(rt, v)


@op("lwr")
def _lwr(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 3
    mem = c.m.rd(a & ~3, 4)
    old = c.r[rt]
    if k == 0:
        c.wr32(rt, mem)
    else:
        lo = ((old & M32) & ((M32 << (32 - 8 * k)) & M32)) | (mem >> (8 * k))
        c.wr(rt, (old & 0xFFFFFFFF00000000) | lo)


@op("swl")
def _swl(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 3
    mem = c.m.rd(a & ~3, 4)
    c.m.wr(a & ~3, 4, ((c.r[rt] & M32) >> (24 - 8 * k)) | (mem & ((0xFFFFFF00 << (8 * k)) & M32)))


@op("swr")
def _swr(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 3
    mem = c.m.rd(a & ~3, 4)
    c.m.wr(a & ~3, 4, (((c.r[rt] & M32) << (8 * k)) & M32) | (mem & (0x00FFFFFF >> (24 - 8 * k))))


@op("ldl")
def _ldl(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 7
    mem = c.m.rd(a & ~7, 8)
    c.wr(rt, (c.r[rt] & (0x00FFFFFFFFFFFFFF >> (8 * k))) | ((mem << (56 - 8 * k)) & M64))


@op("ldr")
def _ldr(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 7
    mem = c.m.rd(a & ~7, 8)
    c.wr(rt, (c.r[rt] & ((0xFFFFFFFFFFFFFF00 << (56 - 8 * k)) & M64)) | (mem >> (8 * k)))


@op("sdl")
def _sdl(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 7
    mem = c.m.rd(a & ~7, 8)
    c.m.wr(a & ~7, 8, (c.r[rt] >> (56 - 8 * k)) | (mem & ((0xFFFFFFFFFFFFFF00 << (8 * k)) & M64)))


@op("sdr")
def _sdr(c, rs, rt, rd, sa, imm, w, pc):
    a = _ea(c, rs, imm)
    k = a & 7
    mem = c.m.rd(a & ~7, 8)
    c.m.wr(a & ~7, 8, ((c.r[rt] << (8 * k)) & M64) | (mem & (0x00FFFFFFFFFFFFFF >> (56 - 8 * k))))


# ---- FPU
@op("mfc1")
def _mfc1(c, rs, rt, rd, sa, imm, w, pc): c.wr32(rt, c.f[rd])


@op("mtc1")
def _mtc1(c, rs, rt, rd, sa, imm, w, pc): c.f[rd] = c.r[rt] & M32


@op("cfc1")
def _cfc1(c, rs, rt, rd, sa, imm, w, pc):
    if rd == 31:
        c.wr32(rt, c.fcr31)
    elif rd == 0:
        c.wr32(rt, 0x2E00)
    else:
        c.wr32(rt, 0)


@op("ctc1")
def _ctc1(c, rs, rt, rd, sa, imm, w, pc):
    if rd == 31:
        c.fcr31 = (c.r[rt] & M32) & FCR31_MASK


FCR31_MASK = 0x0083C078     # the bits of FCR31 the EE keeps (PCSX2's ctc1)


def _f3(name, fn):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        c.f[sa] = fn(c.f[rd], c.f[rt]) & M32
    EXEC[name] = f


_f3("add.s", ee_float.add); _f3("sub.s", ee_float.sub); _f3("mul.s", ee_float.mul); _f3("div.s", ee_float.div)
_f3("max.s", lambda a, b: a if fkey(a) > fkey(b) else b)
_f3("min.s", lambda a, b: a if fkey(a) < fkey(b) else b)


@op("sqrt.s")
def _sqrts(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_sqrt(c.f[rt])


@op("rsqrt.s")
def _rsqrts(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_float.div(c.f[rd], ee_sqrt(c.f[rt]))


@op("abs.s")
def _abss(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = c.f[rd] & 0x7FFFFFFF


@op("neg.s")
def _negs(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = c.f[rd] ^ 0x80000000


@op("mov.s")
def _movs(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = c.f[rd]


@op("cvt.w.s")
def _cvtws(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_cvt_w_s(c.f[rd])


@op("cvt.s.w")
def _cvtsw(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_float.cvtsw(c.f[rd])


@op("adda.s")
def _addas(c, rs, rt, rd, sa, imm, w, pc): c.facc = ee_float.add(c.f[rd], c.f[rt])


@op("suba.s")
def _subas(c, rs, rt, rd, sa, imm, w, pc): c.facc = ee_float.sub(c.f[rd], c.f[rt])


@op("mula.s")
def _mulas(c, rs, rt, rd, sa, imm, w, pc): c.facc = ee_float.mul(c.f[rd], c.f[rt])


@op("madd.s")
def _madds(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_float.add(c.facc, ee_float.mul(c.f[rd], c.f[rt]))


@op("msub.s")
def _msubs(c, rs, rt, rd, sa, imm, w, pc): c.f[sa] = ee_float.sub(c.facc, ee_float.mul(c.f[rd], c.f[rt]))


@op("madda.s")
def _maddas(c, rs, rt, rd, sa, imm, w, pc): c.facc = ee_float.add(c.facc, ee_float.mul(c.f[rd], c.f[rt]))


@op("msuba.s")
def _msubas(c, rs, rt, rd, sa, imm, w, pc): c.facc = ee_float.sub(c.facc, ee_float.mul(c.f[rd], c.f[rt]))


def _setc(c, v):
    c.fcr31 = (c.fcr31 & ~0x800000) | (0x800000 if v else 0)


@op("c.f.s")
def _cfs(c, rs, rt, rd, sa, imm, w, pc): _setc(c, False)


@op("c.eq.s")
def _ceqs(c, rs, rt, rd, sa, imm, w, pc): _setc(c, fkey(c.f[rd]) == fkey(c.f[rt]))


@op("c.lt.s")
def _clts(c, rs, rt, rd, sa, imm, w, pc): _setc(c, fkey(c.f[rd]) < fkey(c.f[rt]))


@op("c.le.s")
def _cles(c, rs, rt, rd, sa, imm, w, pc): _setc(c, fkey(c.f[rd]) <= fkey(c.f[rt]))


# ---- MMI
def _mmi_bin(name, fn):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        c.wq(rd, fn(c.q(rs), c.q(rt)) & M128)
    EXEC[name] = f


def _lanewise(bits, fn, sign=False):
    def g(a, b):
        la, lb = lanes(a, bits), lanes(b, bits)
        if sign:
            return pack([fn(slane(x, bits), slane(y, bits)) for x, y in zip(la, lb)], bits)
        return pack([fn(x, y) for x, y in zip(la, lb)], bits)
    return g


def _sat(bits, lo, hi):
    return lambda x: max(lo, min(hi, x))


for _sfx, _bits in (("w", 32), ("h", 16), ("b", 8)):
    _mmi_bin("padd" + _sfx, _lanewise(_bits, lambda x, y: x + y))
    _mmi_bin("psub" + _sfx, _lanewise(_bits, lambda x, y: x - y))
    _mmi_bin("pcgt" + _sfx, _lanewise(_bits, lambda x, y: -1 if x > y else 0, True))
    _mmi_bin("pceq" + _sfx, _lanewise(_bits, lambda x, y: -1 if x == y else 0))
    _lo, _hi = -(1 << (_bits - 1)), (1 << (_bits - 1)) - 1
    _mmi_bin("padds" + _sfx, _lanewise(_bits, lambda x, y, lo=_lo, hi=_hi: max(lo, min(hi, x + y)), True))
    _mmi_bin("psubs" + _sfx, _lanewise(_bits, lambda x, y, lo=_lo, hi=_hi: max(lo, min(hi, x - y)), True))
    _mx = (1 << _bits) - 1
    _mmi_bin("paddu" + _sfx, _lanewise(_bits, lambda x, y, mx=_mx: min(mx, x + y)))
    _mmi_bin("psubu" + _sfx, _lanewise(_bits, lambda x, y: max(0, x - y)))
_mmi_bin("pmaxw", _lanewise(32, max, True)); _mmi_bin("pmaxh", _lanewise(16, max, True))
_mmi_bin("pminw", _lanewise(32, min, True)); _mmi_bin("pminh", _lanewise(16, min, True))


def _padsbh(a, b):
    la, lb = lanes(a, 16), lanes(b, 16)
    return pack([la[i] - lb[i] if i < 4 else la[i] + lb[i] for i in range(8)], 16)


_mmi_bin("padsbh", _padsbh)


def _abs(bits):
    mn = 1 << (bits - 1)

    def g(a, b):
        out = []
        for x in lanes(b, bits):
            sx = slane(x, bits)
            out.append(mn - 1 if x == mn else (-sx if sx < 0 else sx))
        return pack(out, bits)
    return g


_mmi_bin("pabsw", _abs(32)); _mmi_bin("pabsh", _abs(16))


def _ext(bits, upper):
    def g(a, b):
        la, lb = lanes(a, bits), lanes(b, bits)
        n = len(la) // 2
        off = n if upper else 0
        out = []
        for i in range(n):
            out += [lb[off + i], la[off + i]]
        return pack(out, bits)
    return g


for _sfx, _bits in (("w", 32), ("h", 16), ("b", 8)):
    _mmi_bin("pextl" + _sfx, _ext(_bits, False))
    _mmi_bin("pextu" + _sfx, _ext(_bits, True))


def _ppac(bits):
    def g(a, b):
        la, lb = lanes(a, bits), lanes(b, bits)
        return pack(lb[0::2] + la[0::2], bits)
    return g


_mmi_bin("ppacw", _ppac(32)); _mmi_bin("ppach", _ppac(16)); _mmi_bin("ppacb", _ppac(8))


def _pext5(a, b):
    out = []
    for x in lanes(b, 32):
        out.append(((x & 31) << 3) | (((x >> 5) & 31) << 11) | (((x >> 10) & 31) << 19) | (((x >> 15) & 1) << 31))
    return pack(out, 32)


def _ppac5(a, b):
    out = []
    for x in lanes(b, 32):
        out.append(((x >> 3) & 31) | (((x >> 11) & 31) << 5) | (((x >> 19) & 31) << 10) | (((x >> 31) & 1) << 15))
    return pack(out, 32)


_mmi_bin("pext5", _pext5); _mmi_bin("ppac5", _ppac5)


def _pinth(a, b):
    la, lb = lanes(a, 16), lanes(b, 16)
    out = []
    for i in range(4):
        out += [lb[i], la[4 + i]]
    return pack(out, 16)


def _pinteh(a, b):
    la, lb = lanes(a, 16), lanes(b, 16)
    out = []
    for i in range(4):
        out += [lb[2 * i], la[2 * i]]
    return pack(out, 16)


_mmi_bin("pinth", _pinth); _mmi_bin("pinteh", _pinteh)
_mmi_bin("pcpyld", lambda a, b: (b & M64) | ((a & M64) << 64))
_mmi_bin("pcpyud", lambda a, b: (a >> 64) | ((b >> 64) << 64))
_mmi_bin("pand", lambda a, b: a & b); _mmi_bin("por", lambda a, b: a | b); _mmi_bin("pxor", lambda a, b: a ^ b)
_mmi_bin("pnor", lambda a, b: ~(a | b))


def _perm(src):
    def g(a, b):
        return src(b)
    return g


def _pexeh(b):
    h = lanes(b, 16)
    return pack([h[2], h[1], h[0], h[3], h[6], h[5], h[4], h[7]], 16)


def _pexch(b):
    h = lanes(b, 16)
    return pack([h[0], h[2], h[1], h[3], h[4], h[6], h[5], h[7]], 16)


def _prevh(b):
    h = lanes(b, 16)
    return pack([h[3], h[2], h[1], h[0], h[7], h[6], h[5], h[4]], 16)


def _pexew(b):
    w = lanes(b, 32)
    return pack([w[2], w[1], w[0], w[3]], 32)


def _pexcw(b):
    w = lanes(b, 32)
    return pack([w[0], w[2], w[1], w[3]], 32)


def _prot3w(b):
    w = lanes(b, 32)
    return pack([w[1], w[2], w[0], w[3]], 32)


def _pcpyh(b):
    h = lanes(b, 16)
    return pack([h[0]] * 4 + [h[4]] * 4, 16)


for _n, _f in (("pexeh", _pexeh), ("pexch", _pexch), ("prevh", _prevh), ("pexew", _pexew), ("pexcw", _pexcw), ("prot3w", _prot3w), ("pcpyh", _pcpyh)):
    _mmi_bin(_n, _perm(_f))


def _mmi_shift(name, bits, fn, sign=False):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        sh = sa & (bits - 1)
        ls = lanes(c.q(rt), bits)
        if sign:
            c.wq(rd, pack([fn(slane(x, bits), sh) for x in ls], bits))
        else:
            c.wq(rd, pack([fn(x, sh) for x in ls], bits))
    EXEC[name] = f


_mmi_shift("psllh", 16, lambda x, s: x << s); _mmi_shift("psrlh", 16, lambda x, s: x >> s); _mmi_shift("psrah", 16, lambda x, s: x >> s, True)
_mmi_shift("psllw", 32, lambda x, s: x << s); _mmi_shift("psrlw", 32, lambda x, s: x >> s); _mmi_shift("psraw", 32, lambda x, s: x >> s, True)


def _varshift(name, fn):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a, b = c.q(rs), c.q(rt)
        out = 0
        for k in (0, 2):
            sh = lanes(a, 32)[k] & 31
            v = lanes(b, 32)[k]
            out |= (sx32(fn(v, sh)) & M64) << (32 * k)
        c.wq(rd, out)
    EXEC[name] = f


_varshift("psllvw", lambda v, s: (v << s) & M32); _varshift("psrlvw", lambda v, s: v >> s); _varshift("psravw", lambda v, s: sx32(v) >> s)


@op("qfsrv")
def _qfsrv(c, rs, rt, rd, sa, imm, w, pc):
    v = (c.q(rs) << 128) | c.q(rt)
    c.wq(rd, (v >> (c.sa & 127)) & M128)


@op("pmfhi")
def _pmfhi(c, rs, rt, rd, sa, imm, w, pc): c.wq(rd, c.hi | (c.hi1 << 64))


@op("pmflo")
def _pmflo(c, rs, rt, rd, sa, imm, w, pc): c.wq(rd, c.lo | (c.lo1 << 64))


@op("pmthi")
def _pmthi(c, rs, rt, rd, sa, imm, w, pc): c.hi = c.r[rs]; c.hi1 = c.u[rs]


@op("pmtlo")
def _pmtlo(c, rs, rt, rd, sa, imm, w, pc): c.lo = c.r[rs]; c.lo1 = c.u[rs]


def _hl(c):
    """HI/LO as the 128-bit pair view: four words each"""
    return (lanes(c.hi | (c.hi1 << 64), 32), lanes(c.lo | (c.lo1 << 64), 32))


def _sethl(c, hi, lo):
    h = pack(hi, 32)
    l = pack(lo, 32)
    c.hi, c.hi1 = h & M64, h >> 64
    c.lo, c.lo1 = l & M64, l >> 64


@op("plzcw")
def _plzcw(c, rs, rt, rd, sa, imm, w, pc):
    out = []
    for x in lanes(c.q(rs), 32)[:2]:
        sx = sx32(x)
        v = x ^ (M32 if sx < 0 else 0)
        out.append(31 if v == 0 else 32 - v.bit_length() - 1)
    if rd:
        c.r[rd] = (out[0] | (out[1] << 32)) & M64


@op("pmfhl")
def _pmfhl(c, rs, rt, rd, sa, imm, w, pc):
    hi, lo = _hl(c)
    if sa == 0:
        r = pack([lo[0], hi[0], lo[2], hi[2]], 32)
    elif sa == 1:
        r = pack([lo[1], hi[1], lo[3], hi[3]], 32)
    elif sa == 2:
        out = []
        for k in (0, 2):
            v = s64((hi[k] << 32) | lo[k])
            out.append((0x7FFFFFFF if v >= 0x7FFFFFFF else (-0x80000000 if v <= -0x80000000 else sx32(lo[k]))) & M64)
        r = out[0] | (out[1] << 64)
    elif sa == 3:
        r = pack([lo[0], lo[1], hi[0], hi[1], lo[2], lo[3], hi[2], hi[3]], 16)
    elif sa == 4:
        def s16(x):
            v = sx32(x)
            return max(-32768, min(32767, v))
        r = pack([s16(lo[0]), s16(lo[1]), s16(hi[0]), s16(hi[1]), s16(lo[2]), s16(lo[3]), s16(hi[2]), s16(hi[3])], 16)
    else:
        raise Unsupported("pmfhl fmt")
    c.wq(rd, r)


@op("pmthl")
def _pmthl(c, rs, rt, rd, sa, imm, w, pc):
    if sa != 0:
        raise Unsupported("pmthl fmt")
    hi, lo = _hl(c)
    x = lanes(c.q(rs), 32)
    lo[0], hi[0], lo[2], hi[2] = x[0], x[1], x[2], x[3]
    _sethl(c, hi, lo)


def _pmul_w(name, mode, unsigned):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a, b = lanes(c.q(rs), 32), lanes(c.q(rt), 32)
        hi, lo = _hl(c)
        res = []
        for k in (0, 2):
            x, y = (a[k], b[k]) if unsigned else (sx32(a[k]), sx32(b[k]))
            p = x * y
            acc = (hi[k] << 32) | lo[k]
            v = (p if mode == 0 else (acc + p if mode == 1 else acc - p)) & M64
            lo[k] = sx32(v) & M32
            hi[k] = sx32(v >> 32) & M32
            # the HI/LO words are stored sign extended into the 64-bit halves
            lo[k + 1] = (sx32(v) >> 32) & M32
            hi[k + 1] = (sx32(v >> 32) >> 32) & M32
            res.append(v)
        _sethl(c, hi, lo)
        if rd:
            c.wq(rd, res[0] | (res[1] << 64))
    EXEC[name] = f


_pmul_w("pmultw", 0, False); _pmul_w("pmaddw", 1, False); _pmul_w("pmsubw", 2, False)
_pmul_w("pmultuw", 0, True); _pmul_w("pmadduw", 1, True)


def _pdiv(name, unsigned):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a, b = lanes(c.q(rs), 32), lanes(c.q(rt), 32)
        for k, (hn, ln) in enumerate((("hi", "lo"), ("hi1", "lo1"))):
            x, y = a[2 * k], b[2 * k]
            if unsigned:
                q, r = (-1, x) if y == 0 else (x // y, x % y)
            else:
                x, y = sx32(x), sx32(y)
                if y == 0:
                    q, r = (1 if x < 0 else -1), x
                elif x == -(1 << 31) and y == -1:
                    q, r = -(1 << 31), 0
                else:
                    q = abs(x) // abs(y)
                    q = -q if (x < 0) != (y < 0) else q
                    r = x - q * y
            setattr(c, ln, sx32(q) & M64)
            setattr(c, hn, sx32(r) & M64)
    EXEC[name] = f


_pdiv("pdivw", False); _pdiv("pdivuw", True)


def _pmulh(name, mode):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        a, b = lanes(c.q(rs), 16), lanes(c.q(rt), 16)
        hi, lo = _hl(c)
        p = [slane(a[i], 16) * slane(b[i], 16) for i in range(8)]
        for k in range(4):
            for arr, pv in ((lo, p[2 * k]), (hi, p[2 * k + 1])):
                v = arr[k]
                arr[k] = (pv if mode == 0 else (v + pv if mode == 1 else v - pv)) & M32
        _sethl(c, hi, lo)
        if rd:
            c.wq(rd, pack([lo[0], hi[0], lo[2], hi[2]], 32))
    EXEC[name] = f


_pmulh("pmulth", 0); _pmulh("pmaddh", 1); _pmulh("pmsubh", 2)


# ---- COP2 (VU0 macro mode) -- reference model: host-style single precision (round to nearest, no flags)
def _fv(b):
    return b2f(b)


def _vdest(w):
    return (w >> 21) & 15


def _vlane_ids(dest):
    return [i for i, bit in enumerate((8, 4, 2, 1)) if dest & bit]     # x y z w -> lane 0..3


def _vwrite(c, reg, dest, vals):
    if reg == 0:
        return
    for i in _vlane_ids(dest):
        c.vf[reg][i] = vals[i]


def _make_vu(name):
    """name like vaddx, vmaddq, vmuli, vadd, vmadda..., return exec or None"""
    base = name
    kind = "v"
    acc_dest = False
    for suffix in ("x", "y", "z", "w", "q", "i"):
        pass
    fam = None
    for cand in ("vmadda", "vmsuba", "vadda", "vsuba", "vmula", "vmadd", "vmsub", "vadd", "vsub", "vmul", "vmax", "vmini"):
        if name.startswith(cand):
            rest = name[len(cand):]
            if rest in ("", "x", "y", "z", "w", "q", "i", "ii") :
                fam = cand
                kind = "v" if rest == "" else ("i" if rest == "ii" else rest)
                break
    if fam is None:
        return None

    def f(c, rs, rt, rd, sa, imm, w, pc):
        dest = _vdest(w)
        ft, fs, fd = (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        A = list(c.vf[fs])
        if kind == "v":
            B = list(c.vf[ft])
        elif kind in "xyzw":
            B = [c.vf[ft]["xyzw".index(kind)]] * 4
        elif kind == "q":
            B = [c.vq] * 4
        else:
            B = [c.vi_i] * 4
        res = [0] * 4
        for i in _vlane_ids(dest):
            a, b = A[i], B[i]
            vchk(a, b)
            if fam in ("vmadd", "vmadda", "vmsub", "vmsuba"):
                vchk(c.vacc[i])
            if fam in ("vadd", "vadda"): v = fl_round(_fv(a) + _fv(b))
            elif fam in ("vsub", "vsuba"): v = fl_round(_fv(a) - _fv(b))
            elif fam in ("vmul", "vmula"): v = fl_round(_fv(a) * _fv(b))
            elif fam in ("vmadd", "vmadda"): v = fl_round(_fv(c.vacc[i]) + b2f(fl_round(_fv(a) * _fv(b))))
            elif fam in ("vmsub", "vmsuba"): v = fl_round(_fv(c.vacc[i]) - b2f(fl_round(_fv(a) * _fv(b))))
            elif fam == "vmax": v = a if fkey(a) > fkey(b) else b
            elif fam == "vmini": v = a if fkey(a) < fkey(b) else b
            res[i] = v
        if fam.endswith("a") and fam not in ("vmax", "vmini"):
            for i in _vlane_ids(dest):
                c.vacc[i] = res[i]
        else:
            _vwrite(c, fd, dest, res)
    return f


def fl_to_f(b):
    return b2f(b)


for _n in list(VU1.values()) + list(VU2.values()):
    _f = _make_vu(_n)
    if _f:
        EXEC[_n] = _f


@op("vopmsub")
def _vopmsub(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs, fd = (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
    a, b = c.vf[fs], c.vf[ft]
    vchk(*c.vacc[:3], *a[:3], *b[:3])
    res = [0, 0, 0, 0]
    res[0] = fl_round(_fv(c.vacc[0]) - b2f(fl_round(_fv(a[1]) * _fv(b[2]))))
    res[1] = fl_round(_fv(c.vacc[1]) - b2f(fl_round(_fv(a[2]) * _fv(b[0]))))
    res[2] = fl_round(_fv(c.vacc[2]) - b2f(fl_round(_fv(a[0]) * _fv(b[1]))))
    _vwrite(c, fd, dest & 0xE, res)       # w is not written


@op("vopmula")
def _vopmula(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    a, b = c.vf[fs], c.vf[ft]
    vchk(*a[:3], *b[:3])
    c.vacc[0] = fl_round(_fv(a[1]) * _fv(b[2]))
    c.vacc[1] = fl_round(_fv(a[2]) * _fv(b[0]))
    c.vacc[2] = fl_round(_fv(a[0]) * _fv(b[1]))


@op("vabs")
def _vabs(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    _vwrite(c, ft, dest, [x & 0x7FFFFFFF for x in c.vf[fs]])


@op("vmove")
def _vmove(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    _vwrite(c, ft, dest, list(c.vf[fs]))


@op("vmr32")
def _vmr32(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    s = c.vf[fs]
    _vwrite(c, ft, dest, [s[1], s[2], s[3], s[0]])


def _vcvt_scale(n):
    return 1 << n


def _make_ftoi(n):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
        out = []
        for x in c.vf[fs]:
            if not vfloat_ok(x):
                out.append(0)
                continue
            v = int(b2f(x) * (1 << n))
            out.append(max(-(1 << 31), min((1 << 31) - 1, v)) & M32)
        for i in _vlane_ids(dest):
            vchk(c.vf[fs][i])
        _vwrite(c, ft, dest, out)
    return f


def _make_itof(n):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
        out = [fl_round(sx32(x) / (1 << n)) for x in c.vf[fs]]
        _vwrite(c, ft, dest, out)
    return f


for _n, _s in (("0", 0), ("4", 4), ("12", 12), ("15", 15)):
    EXEC["vftoi" + _n] = _make_ftoi(_s)
    EXEC["vitof" + _n] = _make_itof(_s)


@op("vclipw")
def _vclipw(c, rs, rt, rd, sa, imm, w, pc):
    ft, fs = (w >> 16) & 31, (w >> 11) & 31
    vchk(c.vf[ft][3], *c.vf[fs][:3])
    wv = abs(b2f(c.vf[ft][3]))
    x, y, z = (b2f(c.vf[fs][i]) for i in range(3))
    bits = (x > wv) | ((x < -wv) << 1) | ((y > wv) << 2) | ((y < -wv) << 3) | ((z > wv) << 4) | ((z < -wv) << 5)
    c.vi[18] = ((c.vi[18] << 6) | bits) & 0xFFFFFF


def _vfsf(c, reg, f):
    return c.vf[reg][f]


@op("vdiv")
def _vdiv(c, rs, rt, rd, sa, imm, w, pc):
    ftf, fsf = (w >> 23) & 3, (w >> 21) & 3
    a, b = _vfsf(c, (w >> 11) & 31, fsf), _vfsf(c, (w >> 16) & 31, ftf)
    vchk(a, b)
    if not b & 0x7F800000:
        c.vq = ((a ^ b) & 0x80000000) | 0x7F7FFFFF
    else:
        c.vq = fl_round(b2f(a) / b2f(b))


@op("vsqrt")
def _vsqrt(c, rs, rt, rd, sa, imm, w, pc):
    ftf = (w >> 23) & 3
    b = _vfsf(c, (w >> 16) & 31, ftf) & 0x7FFFFFFF
    vchk(b)
    import math
    c.vq = fl_round(math.sqrt(b2f(b)))


@op("vrsqrt")
def _vrsqrt(c, rs, rt, rd, sa, imm, w, pc):
    import math
    ftf, fsf = (w >> 23) & 3, (w >> 21) & 3
    a, b = _vfsf(c, (w >> 11) & 31, fsf), _vfsf(c, (w >> 16) & 31, ftf) & 0x7FFFFFFF
    vchk(a, b)
    s = fl_round(math.sqrt(b2f(b)))
    if not s & 0x7F800000:
        c.vq = ((a ^ s) & 0x80000000) | 0x7F7FFFFF
    else:
        c.vq = fl_round(b2f(a) / b2f(s))


EXEC["vnop"] = lambda c, *a: None
EXEC["vwaitq"] = lambda c, *a: None


def _vmem(c, idx):
    return VUM_BASE + ((idx & 0xFF) << 4)


@op("vlqi")
def _vlqi(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    v = lanes(c.m.rd(_vmem(c, c.vi[fs]), 16), 32)
    _vwrite(c, ft, dest, v)
    if fs:
        c.vi[fs] = (c.vi[fs] + 1) & 0xFFFF


@op("vlqd")
def _vlqd(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); ft, fs = (w >> 16) & 31, (w >> 11) & 31
    if fs:
        c.vi[fs] = (c.vi[fs] - 1) & 0xFFFF
    v = lanes(c.m.rd(_vmem(c, c.vi[fs]), 16), 32)
    _vwrite(c, ft, dest, v)


def _vsq_store(c, dest, fs_vec, idx):
    a = _vmem(c, idx)
    for i in _vlane_ids(dest):
        c.m.wr(a + 4 * i, 4, fs_vec[i])


@op("vsqi")
def _vsqi(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); fs, ft = (w >> 11) & 31, (w >> 16) & 31      # sqi: vf[fs] -> (vi[ft]++)
    _vsq_store(c, dest, c.vf[fs], c.vi[ft])
    if ft:
        c.vi[ft] = (c.vi[ft] + 1) & 0xFFFF


@op("vsqd")
def _vsqd(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w); fs, ft = (w >> 11) & 31, (w >> 16) & 31
    if ft:
        c.vi[ft] = (c.vi[ft] - 1) & 0xFFFF
    _vsq_store(c, dest, c.vf[fs], c.vi[ft])


@op("vmtir")
def _vmtir(c, rs, rt, rd, sa, imm, w, pc):
    fsf = (w >> 21) & 3
    c.vi[(w >> 16) & 15] = c.vf[(w >> 11) & 31][fsf] & 0xFFFF if ((w >> 16) & 15) else 0


@op("vmfir")
def _vmfir(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w)
    v = sx16(c.vi[(w >> 11) & 15]) & M32
    _vwrite(c, (w >> 16) & 31, dest, [v] * 4)


@op("vilwr")
def _vilwr(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w)
    it, isr = (w >> 16) & 15, (w >> 11) & 15
    lane = _vlane_ids(dest)
    if not it:
        return
    # the one field selected by dest (x/y/z/w): load 16 bits from that word
    a = _vmem(c, c.vi[isr]) + 4 * (lane[0] if lane else 0)
    c.vi[it] = c.m.rd(a, 4) & 0xFFFF


@op("viswr")
def _viswr(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w)
    it, isr = (w >> 16) & 15, (w >> 11) & 15
    for i in _vlane_ids(dest):
        c.m.wr(_vmem(c, c.vi[isr]) + 4 * i, 4, c.vi[it])


def _vi3(name, fn):
    def f(c, rs, rt, rd, sa, imm, w, pc):
        ft, fs, fd = (w >> 16) & 15, (w >> 11) & 15, (w >> 6) & 15
        if fd:
            c.vi[fd] = fn(c.vi[fs], c.vi[ft]) & 0xFFFF
    EXEC[name] = f


_vi3("viadd", lambda a, b: a + b); _vi3("visub", lambda a, b: a - b); _vi3("viand", lambda a, b: a & b); _vi3("vior", lambda a, b: a | b)


@op("viaddi")
def _viaddi(c, rs, rt, rd, sa, imm, w, pc):
    ft, fs = (w >> 16) & 15, (w >> 11) & 15
    i5 = (w >> 6) & 31
    imm5 = i5 - 32 if i5 & 16 else i5
    if ft:
        c.vi[ft] = (c.vi[fs] + imm5) & 0xFFFF


@op("vrnext")
def _vrnext(c, rs, rt, rd, sa, imm, w, pc):
    dest = _vdest(w)
    r = c.vr
    nx = ((r << 1) | (((r >> 4) ^ (r >> 22)) & 1)) & 0x7FFFFF
    c.vr = nx | 0x3F800000
    _vwrite(c, (w >> 16) & 31, dest, [c.vr] * 4)


@op("vrget")
def _vrget(c, rs, rt, rd, sa, imm, w, pc):
    _vwrite(c, (w >> 16) & 31, _vdest(w), [c.vr] * 4)


@op("vrinit")
def _vrinit(c, rs, rt, rd, sa, imm, w, pc):
    c.vr = 0x3F800000 | (c.vf[(w >> 11) & 31][(w >> 21) & 3] & 0x7FFFFF)


@op("vrxor")
def _vrxor(c, rs, rt, rd, sa, imm, w, pc):
    c.vr = 0x3F800000 | ((c.vr ^ c.vf[(w >> 11) & 31][(w >> 21) & 3]) & 0x7FFFFF)


@op("qmfc2")
def _qmfc2(c, rs, rt, rd, sa, imm, w, pc): c.wq(rt, pack(c.vf[rd], 32))


@op("qmtc2")
def _qmtc2(c, rs, rt, rd, sa, imm, w, pc):
    if rd:
        c.vf[rd] = lanes(c.q(rt), 32)


@op("cfc2")
def _cfc2(c, rs, rt, rd, sa, imm, w, pc):
    if rd == 20: v = c.vr
    elif rd == 21: v = c.vi_i
    elif rd == 22: v = c.vq
    else: v = c.vi[rd]
    c.wr32(rt, v)


@op("ctc2")
def _ctc2(c, rs, rt, rd, sa, imm, w, pc):
    v = c.r[rt] & M32
    if rd == 0:
        return
    if rd == 18: c.vi[18] = v & 0xFFFFFF
    elif rd == 20: c.vr = v
    elif rd == 21: c.vi_i = v
    elif rd == 22: c.vq = v
    elif rd < 16: c.vi[rd] = v & 0xFFFF
    else: c.vi[rd] = v
