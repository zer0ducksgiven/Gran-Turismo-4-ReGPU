#!/usr/bin/env python3
r"""Random R5900 programs for the fuzz tier of tools/specii_difftest.py (build time only).

Writes a synthetic image (code at 0x100000+, helper functions every 64 KB, jump tables at 0x400000+) plus
functions.csv and jumptables.json, in the layout tools/recomp_full.py --build reads.  Every program is a
short sequence of units (one random instruction, a forward branch with its delay slot, a call to a helper)
between a prologue and an epilogue, so it always terminates and returns with `jr $ra`.  Uses the instruction
table of specii_refcpu.py (so it encodes only what the reference can execute).
"""
import json
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import specii_refcpu as R  # noqa: E402

IMG_SIZE = 0x740000
CODE_BASE = 0x100000
HELPER_STRIDE = 0x10000
TABLE_BASE = 0x400000
PTR = [4, 5, 6, 7, 29]
DEST = [1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27]
SRC = DEST + [4, 5, 6, 7, 0, 0]

# instructions the generator never emits as a plain item
NEVER = {"syscall", "break", "tge", "tgeu", "tlt", "tltu", "teq", "tne", "tgei", "tgeiu", "tlti", "tltiu", "teqi", "tnei",
         "mfc0", "mtc0", "vcallms", "vcallmsr", "j", "jal", "jr", "jalr", "unknown", "phmadh", "phmsbh", "pdivbw",
         "beq", "bne", "blez", "bgtz", "bltz", "bgez", "beql", "bnel", "blezl", "bgtzl", "bltzl", "bgezl", "bltzal", "bgezal",
         "bltzall", "bgezall", "bc1f", "bc1t", "bc1fl", "bc1tl", "bc2f", "bc2t", "bc2fl", "bc2tl"}
BRANCHES = ["beq", "bne", "blez", "bgtz", "bltz", "bgez", "beql", "bnel", "blezl", "bgtzl", "bltzl", "bgezl",
            "bc1f", "bc1t", "bc1fl", "bc1tl", "bc2f", "bc2t", "bc2fl", "bc2tl"]
LINKS = ["bltzal", "bgezal", "bltzall", "bgezall"]

MEM_SIZE = {"lb": 1, "lbu": 1, "sb": 1, "lh": 2, "lhu": 2, "sh": 2, "lw": 4, "lwu": 4, "sw": 4, "lwc1": 4, "swc1": 4,
            "ld": 8, "sd": 8, "lq": 16, "sq": 16, "lqc2": 16, "sqc2": 16,
            "lwl": 0, "lwr": 0, "swl": 0, "swr": 0, "ldl": 0, "ldr": 0, "sdl": 0, "sdr": 0, "cache": 0, "pref": 0}
STORES = {"sb", "sh", "sw", "sd", "sq", "swc1", "sqc2", "swl", "swr", "sdl", "sdr"}
IMM_ALU = {"addi", "addiu", "slti", "sltiu", "andi", "ori", "xori", "daddi", "daddiu"}
SHIFT_I = {"sll", "srl", "sra", "dsll", "dsrl", "dsra", "dsll32", "dsrl32", "dsra32", "psllh", "psrlh", "psrah", "psllw", "psrlw", "psraw"}
FP3 = {"add.s", "sub.s", "mul.s", "div.s", "max.s", "min.s", "madd.s", "msub.s", "rsqrt.s"}
FP2 = {"abs.s", "mov.s", "neg.s", "cvt.w.s", "cvt.s.w"}
FPACC = {"adda.s", "suba.s", "mula.s", "madda.s", "msuba.s"}
FPCMP = {"c.f.s", "c.eq.s", "c.lt.s", "c.le.s"}
VU_VI3 = {"viadd", "visub", "viand", "vior", "viaddi"}


class Gen:
    def __init__(self, rng, helpers_near):
        self.rng = rng
        self.helpers = helpers_near          # function addr -> list of helper addresses (per call site, nearest copy)
        self.names = [t[0] for t in R.TABLE if t[0] not in NEVER]

    # ---- operand pools
    def dest(self):
        return 0 if self.rng.random() < 0.02 else self.rng.choice(DEST)

    def src(self):
        return self.rng.choice(SRC)

    def fpr(self):
        return self.rng.randrange(0, 12)

    def vf(self):
        return self.rng.randrange(0, 8)

    def vi(self, nz=True):
        return self.rng.randrange(1 if nz else 0, 8)

    def imm16(self):
        r = self.rng.random()
        if r < 0.3:
            return self.rng.choice((0, 1, 2, 0x7FFF, 0x8000, 0xFFFF, 0xFFFE, 0x00FF, 0xFF00, 0x1234, 0x8001))
        return self.rng.getrandbits(16)

    # ---- one plain instruction
    def instr(self, name, in_call_frame=False):
        rng = self.rng
        n, mask, val, free = R._BYNAME[name]
        kw = {}
        if name in MEM_SIZE:
            size = MEM_SIZE[name]
            base = rng.choice(PTR)
            kw["rs"] = base
            if name in ("cache", "pref"):
                kw["rt"] = rng.randrange(0, 32)
                kw["imm"] = rng.getrandbits(16)
                return R.encode(name, **kw)
            lo = 16 if base == 29 else -0x200
            if size:
                off = rng.randrange(lo // size - (1 if lo < 0 else 0), 0x600 // size) * size
                off = max(off, lo) if base == 29 else off
                if base == 29 and off < 16:
                    off = 16 + (off & 0xF0)
            else:
                off = rng.randrange(lo, 0x600)
            kw["imm"] = off & 0xFFFF
            if name in ("lwc1", "swc1"):
                kw["rt"] = self.fpr()
            elif name in ("lqc2", "sqc2"):
                kw["rt"] = self.vf()
            elif name in STORES:
                kw["rt"] = self.src()
            else:
                kw["rt"] = self.dest()
            return R.encode(name, **kw)
        for f in free:
            if f == "rs":
                kw["rs"] = self.src()
            elif f == "rt":
                kw["rt"] = self.src()
            elif f == "rd":
                kw["rd"] = self.dest()
            elif f == "sa":
                kw["sa"] = rng.randrange(0, 32)
            elif f == "imm":
                kw["imm"] = self.imm16()
            elif f == "dest":
                kw["dest"] = rng.randrange(1, 16) if rng.random() < 0.95 else 0
            elif f in ("ftf", "fsf"):
                kw[f] = rng.randrange(0, 4)
            elif f == "code":
                kw["code"] = rng.getrandbits(10)
            elif f == "tgt":
                kw["tgt"] = 0
        # per-name field roles
        if name in IMM_ALU or name == "lui":
            kw["rt"] = self.dest()
        elif name in SHIFT_I:
            kw["rt"] = self.src(); kw["rd"] = self.dest()
        elif name in ("mfhi", "mflo", "mfhi1", "mflo1", "pmfhi", "pmflo", "mfsa"):
            kw["rd"] = self.dest()
        elif name == "pmfhl":
            kw["rd"] = self.dest(); kw["sa"] = rng.randrange(0, 5)
        elif name == "pmthl":
            kw["rs"] = self.src(); kw["sa"] = 0
        elif name == "plzcw":
            kw["rs"] = self.src(); kw["rd"] = self.dest()
        elif name in ("mult1", "multu1", "madd1", "maddu1", "madd", "maddu", "mult", "multu"):
            kw["rd"] = self.dest()
        elif name in ("mfc1", "cfc1"):
            kw["rt"] = self.dest(); kw["rd"] = self.fpr() if name == "mfc1" else rng.choice((31, 0))
        elif name in ("mtc1", "ctc1"):
            kw["rt"] = self.src(); kw["rd"] = self.fpr() if name == "mtc1" else 31
        elif name in FP3:
            kw["rt"], kw["rd"], kw["sa"] = self.fpr(), self.fpr(), self.fpr()
        elif name in FP2:
            kw["rd"], kw["sa"] = self.fpr(), self.fpr()
        elif name == "sqrt.s":
            kw["rt"], kw["sa"] = self.fpr(), self.fpr()
        elif name in FPACC or name in FPCMP:
            kw["rt"], kw["rd"] = self.fpr(), self.fpr()
        elif name == "qmfc2":
            kw["rt"] = self.dest(); kw["rd"] = self.vf()
        elif name == "qmtc2":
            kw["rt"] = self.src(); kw["rd"] = self.vf()
        elif name == "cfc2":
            kw["rt"] = self.dest(); kw["rd"] = rng.randrange(0, 32)
        elif name == "ctc2":
            kw["rt"] = self.src(); kw["rd"] = rng.randrange(0, 32)
        elif name in VU_VI3:
            kw["rt"], kw["rd"] = self.vi(False), self.vi(False)
            kw["sa"] = self.vi() if name != "viaddi" else rng.randrange(0, 32)
        elif name in ("vlqi", "vlqd"):
            kw["rt"], kw["rd"] = self.vf(), self.vi(rng.random() < 0.8)
        elif name in ("vsqi", "vsqd"):
            kw["rt"], kw["rd"] = self.vi(rng.random() < 0.8), self.vf()
        elif name == "vmtir":
            kw["rt"], kw["rd"] = self.vi(), self.vf()
        elif name == "vmfir":
            kw["rt"], kw["rd"] = self.vf(), self.vi(False)
        elif name in ("vilwr", "viswr"):
            kw["rt"], kw["rd"] = self.vi(), self.vi()
            kw["dest"] = rng.choice((8, 4, 2, 1))
        elif name in ("vrnext", "vrget"):
            kw["rt"] = self.vf()
        elif name in ("vrinit", "vrxor"):
            kw["rd"] = self.vf()
        elif name == "vclipw":
            kw["rt"], kw["rd"] = self.vf(), self.vf()
        elif name in ("vopmsub", "vopmula"):
            kw["dest"] = 14
            kw["rt"], kw["rd"] = self.vf(), self.vf()
            if name == "vopmsub":
                kw["sa"] = self.vf()
        elif name in ("vdiv", "vrsqrt"):
            kw["rt"], kw["rd"] = self.vf(), self.vf()
        elif name == "vsqrt":
            kw["rt"] = self.vf()
        elif name.startswith("v") and name not in ("vnop", "vwaitq"):
            kw["rt"], kw["rd"] = self.vf(), self.vf()
            if "sa" in free:
                kw["sa"] = self.vf()
        elif name in ("pmaddw", "pmsubw", "pmultw", "pmultuw", "pmadduw", "pmaddh", "pmsubh", "pmulth"):
            pass
        elif name in ("pdivw", "pdivuw"):
            pass
        return R.encode(name, **kw)

    def plain(self, name=None):
        if name is None:
            name = self.rng.choice(self.names)
        return self.instr(name)

    def slot(self):
        """an instruction safe in a delay slot (any plain one; never a branch)"""
        return self.plain()


def helpers_for(base):
    """words of the four helpers of a copy at `base`; returns {addr: [words]}"""
    def enc(n, **kw): return R.encode(n, **kw)
    h0 = [enc("addiu", rs=2, rt=2, imm=1), enc("addu", rs=3, rt=4, rd=3), enc("jr", rs=31), 0]
    h1 = [enc("mtc1", rt=2, rd=1), enc("add.s", rt=1, rd=2, sa=2), enc("jr", rs=31), enc("mfc1", rt=3, rd=2)]
    h2 = [enc("sw", rs=5, rt=2, imm=0), enc("lw", rs=5, rt=3, imm=0), enc("jr", rs=31), 0]
    a0 = base
    jal0 = enc("jal", tgt=(a0 + 8) >> 2 & 0x3FFFFFF) if False else None
    h3 = [enc("addiu", rs=29, rt=29, imm=0xFFF0), enc("sd", rs=29, rt=31, imm=0), enc("jal", tgt=(base >> 2) & 0x3FFFFFF), 0,
          enc("ld", rs=29, rt=31, imm=0), enc("jr", rs=31), enc("addiu", rs=29, rt=29, imm=16)]
    return {base: h0, base + 0x40: h1, base + 0x80: h2, base + 0xC0: h3}


def gen_programs(n, seed):
    rng = random.Random(seed)
    img = bytearray(IMG_SIZE)
    funcs = []     # (addr, size)
    tables = []
    cursor = {}
    for k in range(16):
        base = CODE_BASE + k * HELPER_STRIDE
        for a, ws in helpers_for(base).items():
            struct.pack_into("<%dI" % len(ws), img, a, *ws)
            funcs.append((a, 4 * len(ws)))
        cursor[k] = base + 0x100
    gen = Gen(rng, None)
    nswitch = 0
    infos = {}
    for pi in range(n):
        k = rng.randrange(0, 16)
        addr = cursor[k]
        if addr > CODE_BASE + k * HELPER_STRIDE + HELPER_STRIDE - 0x400:
            k = min(range(16), key=lambda j: cursor[j])
            addr = cursor[k]
        hb = CODE_BASE + k * HELPER_STRIDE
        words, switch = gen_one(rng, gen, addr, hb, nswitch)
        if switch:
            tbl, blocks = switch
            tables.append(tbl)
            nswitch += 1
        struct.pack_into("<%dI" % len(words), img, addr, *words)
        if switch:
            for a, ws in tbl["data"].items():
                struct.pack_into("<I", img, a, ws)
        funcs.append((addr, 4 * len(words)))
        infos[addr] = {"addr": addr, "size": 4 * len(words)}
        cursor[k] = (addr + 4 * len(words) + 15) & ~15
        # a gap of zero words keeps the next function distinct
    return img, funcs, tables, infos


def gen_one(rng, gen, addr, hb, nswitch):
    r = rng.random()
    if r < 0.03:
        return gen_switch(rng, gen, addr, nswitch)
    single = rng.random() < 0.45
    nunits = rng.randint(1, 2) if single else rng.randint(3, 10)
    has_call = (not single) and rng.random() < 0.35
    units = []
    if single:
        target = gen.plain()
        pre = [gen.plain() for _ in range(rng.randint(0, 2))]
        post = [gen.plain() for _ in range(rng.randint(0, 1))]
        for w in pre + [target] + post:
            units.append(("w", w))
        # sometimes a single instruction in a branch delay slot
        if rng.random() < 0.15:
            units.append(("br", rng.choice(BRANCHES), 0, gen.plain(name=None) if False else target))
    else:
        for _ in range(nunits):
            q = rng.random()
            if q < 0.05:
                units.append(("loop", [gen.plain() for _ in range(rng.randint(1, 3))], rng.randint(1, 4), rng.random() < 0.3, gen.slot()))
            elif q < 0.22:
                units.append(("br", rng.choice(BRANCHES + ["j", "j"]), rng.randint(0, 3), gen.slot()))
            elif q < 0.30 and has_call:
                units.append(("call", rng.choice(("jal", "jalr", "bal")), rng.randrange(0, 3), gen.slot()))
            else:
                units.append(("w", gen.plain()))
    prologue = []
    epilogue = []
    uses_call = any(u[0] == "call" for u in units)
    tail = rng.random() < 0.12
    th = hb + 0x40 * rng.randrange(0, 3)       # a helper that returns with jr $ra
    if uses_call:
        prologue = [R.encode("addiu", rs=29, rt=29, imm=0xFFF0), R.encode("sd", rs=29, rt=31, imm=0)]
        epilogue = [R.encode("ld", rs=29, rt=31, imm=0),
                    R.encode("j", tgt=(th >> 2) & 0x3FFFFFF) if tail else R.encode("jr", rs=31), R.encode("addiu", rs=29, rt=29, imm=16)]
    else:
        epilogue = [R.encode("j", tgt=(th >> 2) & 0x3FFFFFF) if tail else R.encode("jr", rs=31), gen.slot() if rng.random() < 0.5 else 0]
    # layout
    sizes = []
    for u in units:
        if u[0] == "w":
            sizes.append(1)
        elif u[0] == "loop":
            sizes.append(len(u[1]) + 4)
        elif u[0] == "br":
            sizes.append(2)
        else:
            sizes.append(2 if u[1] == "bal" else (4 if u[1] == "jalr" else 2))
    starts = []
    pos = len(prologue)
    for sz in sizes:
        starts.append(pos)
        pos += sz
    epi = pos
    words = list(prologue)
    for i, u in enumerate(units):
        if u[0] == "w":
            words.append(u[1])
        elif u[0] == "loop":
            body, count, likely, slot = u[1], u[2], u[3], u[4]
            words.append(R.encode("addiu", rs=0, rt=30, imm=count))
            top = len(words)
            words += body
            words.append(R.encode("addiu", rs=30, rt=30, imm=0xFFFF))
            off = top - (len(words) + 1)
            words += [R.encode("bnel" if likely else "bne", rs=30, rt=0, imm=off & 0xFFFF), slot]
        elif u[0] == "br":
            name = u[1]
            tidx = min(i + 1 + (u[2] if single is False else 0), len(units))
            tgt_word = starts[tidx] if tidx < len(units) else epi
            if name == "j":
                words += [R.encode("j", tgt=((addr + 4 * tgt_word) >> 2) & 0x3FFFFFF), u[3]]
                continue
            off = tgt_word - (starts[i] + 1)
            bw = branch_word(rng, gen, name, off)
            words += [bw, u[3]]
        else:
            kind, hsel, slot = u[1], u[2], u[3]
            h = hb + 0x40 * hsel if hsel < 4 else hb
            if kind == "jal":
                words += [R.encode("jal", tgt=(h >> 2) & 0x3FFFFFF), slot]
            elif kind == "jalr":
                reg = rng.choice((25, 16, 17, 24))
                words += [R.encode("lui", rt=reg, imm=h >> 16), R.encode("ori", rs=reg, rt=reg, imm=h & 0xFFFF),
                          R.encode("jalr", rs=reg, rd=31), slot]
            else:   # bal-like: a branch and link with an always-or-never condition
                here = addr + 4 * (len(words))
                off = (h - (here + 4)) >> 2
                name = rng.choice(LINKS)
                rs = rng.choice((0, 0, 4, 5, 2))
                words += [R.encode(name, rs=rs, imm=off & 0xFFFF), slot]
    words += epilogue
    return words, None


def branch_word(rng, gen, name, off):
    off &= 0xFFFF
    q = rng.random()
    if name in ("beq", "bne", "beql", "bnel"):
        rs = gen.src()
        rt = rs if q < 0.15 else gen.src()
        return R.encode(name, rs=rs, rt=rt, imm=off)
    if name in ("blez", "bgtz", "bltz", "bgez", "blezl", "bgtzl", "bltzl", "bgezl"):
        rs = 0 if q < 0.1 else gen.src()
        return R.encode(name, rs=rs, imm=off)
    return R.encode(name, imm=off)      # bc1x, bc2x


def gen_switch(rng, gen, addr, nswitch):
    tbl_addr = TABLE_BASE + 16 * nswitch
    hi, lo = tbl_addr >> 16, tbl_addr & 0xFFFF
    pre = [R.encode("lw", rs=5, rt=8, imm=rng.randrange(0, 64) * 4), R.encode("andi", rs=8, rt=8, imm=3),
           R.encode("sll", rt=8, rd=8, sa=2), R.encode("lui", rt=9, imm=hi), R.encode("addu", rs=9, rt=8, rd=9),
           R.encode("lw", rs=9, rt=9, imm=lo), 0, R.encode("jr", rs=9), R.encode("ori", rs=3, rt=3, imm=1)]
    base = len(pre)
    words = list(pre)
    targets = []
    for k in range(4):
        targets.append(addr + 4 * len(words))
        words += [gen.plain(), R.encode("jr", rs=31), 0]
    jr_addr = addr + 4 * 7
    tbl = {"jr": f"{jr_addr:08X}", "func": f"{addr:08X}", "base": f"{tbl_addr:08X}", "count": 4, "bound": "sltiu",
           "targets": [f"{t:08X}" for t in targets], "targets_in_function": 4,
           "data": {tbl_addr + 4 * k: targets[k] for k in range(4)}}
    return words, (tbl, None)


def write_build(outdir, n, seed):
    img, funcs, tables, infos = gen_programs(n, seed)
    os.makedirs(outdir, exist_ok=True)
    open(os.path.join(outdir, "image.bin"), "wb").write(bytes(img))
    with open(os.path.join(outdir, "functions.csv"), "w") as f:
        f.write("addr,size,name\n")
        for a, sz in sorted(funcs):
            f.write(f"{a:08X},{sz},func_{a:08X}\n")
    jt = {"tables": [{k: v for k, v in t.items() if k != "data"} for t in tables], "unresolved": []}
    json.dump(jt, open(os.path.join(outdir, "jumptables.json"), "w"), indent=1)
    return infos, funcs


if __name__ == "__main__":
    out = sys.argv[1]
    n = int(sys.argv[2])
    infos, funcs = write_build(out, n, int(sys.argv[3]) if len(sys.argv) > 3 else 1)
    print(len(funcs), "functions")
