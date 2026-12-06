"""R5900 instruction decoder for the Spec II recompiler (build time only).

decode(word) -> Insn: a mnemonic plus the raw fields.  The tables below follow the EE Core user's
manual encodings (MIPS III + MMI + COP1 + COP2 macro mode).  Unknown encodings decode to mnemonic
"?" so the translator can route them to gt4s_unhandled and count them.

Only fields are decoded here; semantics live in tools/recomp_full.py.
"""
from collections import namedtuple

Insn = namedtuple("Insn", "word op rs rt rd sa fn imm mn")

SPECIAL = {
    0x00: "sll", 0x02: "srl", 0x03: "sra", 0x04: "sllv", 0x06: "srlv", 0x07: "srav",
    0x08: "jr", 0x09: "jalr", 0x0A: "movz", 0x0B: "movn", 0x0C: "syscall", 0x0D: "break", 0x0F: "sync",
    0x10: "mfhi", 0x11: "mthi", 0x12: "mflo", 0x13: "mtlo", 0x14: "dsllv", 0x16: "dsrlv", 0x17: "dsrav",
    0x18: "mult", 0x19: "multu", 0x1A: "div", 0x1B: "divu",
    0x20: "add", 0x21: "addu", 0x22: "sub", 0x23: "subu", 0x24: "and", 0x25: "or", 0x26: "xor", 0x27: "nor",
    0x28: "mfsa", 0x29: "mtsa", 0x2A: "slt", 0x2B: "sltu", 0x2C: "dadd", 0x2D: "daddu", 0x2E: "dsub", 0x2F: "dsubu",
    0x30: "tge", 0x31: "tgeu", 0x32: "tlt", 0x33: "tltu", 0x34: "teq", 0x36: "tne",
    0x38: "dsll", 0x3A: "dsrl", 0x3B: "dsra", 0x3C: "dsll32", 0x3E: "dsrl32", 0x3F: "dsra32",
}
REGIMM = {
    0x00: "bltz", 0x01: "bgez", 0x02: "bltzl", 0x03: "bgezl",
    0x08: "tgei", 0x09: "tgeiu", 0x0A: "tlti", 0x0B: "tltiu", 0x0C: "teqi", 0x0E: "tnei",
    0x10: "bltzal", 0x11: "bgezal", 0x12: "bltzall", 0x13: "bgezall", 0x18: "mtsab", 0x19: "mtsah",
}
PRIMARY = {
    0x02: "j", 0x03: "jal", 0x04: "beq", 0x05: "bne", 0x06: "blez", 0x07: "bgtz",
    0x08: "addi", 0x09: "addiu", 0x0A: "slti", 0x0B: "sltiu", 0x0C: "andi", 0x0D: "ori", 0x0E: "xori", 0x0F: "lui",
    0x14: "beql", 0x15: "bnel", 0x16: "blezl", 0x17: "bgtzl", 0x18: "daddi", 0x19: "daddiu",
    0x1A: "ldl", 0x1B: "ldr", 0x1E: "lq", 0x1F: "sq",
    0x20: "lb", 0x21: "lh", 0x22: "lwl", 0x23: "lw", 0x24: "lbu", 0x25: "lhu", 0x26: "lwr", 0x27: "lwu",
    0x28: "sb", 0x29: "sh", 0x2A: "swl", 0x2B: "sw", 0x2C: "sdl", 0x2D: "sdr", 0x2E: "swr", 0x2F: "cache",
    0x31: "lwc1", 0x33: "pref", 0x36: "lqc2", 0x37: "ld", 0x39: "swc1", 0x3E: "sqc2", 0x3F: "sd",
}
# MMI (opcode 0x1C) function field
MMI = {
    0x00: "madd", 0x01: "maddu", 0x04: "plzcw", 0x10: "mfhi1", 0x11: "mthi1", 0x12: "mflo1", 0x13: "mtlo1",
    0x18: "mult1", 0x19: "multu1", 0x1A: "div1", 0x1B: "divu1", 0x20: "madd1", 0x21: "maddu1",
    0x30: "pmfhl", 0x31: "pmthl", 0x34: "psllh", 0x36: "psrlh", 0x37: "psrah", 0x3C: "psllw", 0x3E: "psrlw", 0x3F: "psraw",
}
# MMI0 (fn 0x08), MMI1 (0x28), MMI2 (0x09), MMI3 (0x29) keyed by the sa field
MMI0 = {
    0x00: "paddw", 0x01: "psubw", 0x02: "pcgtw", 0x03: "pmaxw", 0x04: "paddh", 0x05: "psubh", 0x06: "pcgth",
    0x07: "pmaxh", 0x08: "paddb", 0x09: "psubb", 0x0A: "pcgtb", 0x10: "paddsw", 0x11: "psubsw", 0x12: "pextlw",
    0x13: "ppacw", 0x14: "paddsh", 0x15: "psubsh", 0x16: "pextlh", 0x17: "ppach", 0x18: "paddsb", 0x19: "psubsb",
    0x1A: "pextlb", 0x1B: "ppacb", 0x1E: "pext5", 0x1F: "ppac5",
}
MMI1 = {
    0x01: "pabsw", 0x02: "pceqw", 0x03: "pminw", 0x04: "padsbh", 0x05: "pabsh", 0x06: "pceqh", 0x07: "pminh",
    0x0A: "pceqb", 0x10: "padduw", 0x11: "psubuw", 0x12: "pextuw", 0x14: "padduh", 0x15: "psubuh", 0x16: "pextuh",
    0x18: "paddub", 0x19: "psubub", 0x1A: "pextub", 0x1B: "qfsrv",
}
MMI2 = {
    0x00: "pmaddw", 0x02: "psllvw", 0x03: "psrlvw", 0x04: "pmsubw", 0x08: "pmfhi", 0x09: "pmflo", 0x0A: "pinth",
    0x0C: "pmultw", 0x0D: "pdivw", 0x0E: "pcpyld", 0x10: "pmaddh", 0x11: "phmadh", 0x12: "pand", 0x13: "pxor",
    0x14: "pmsubh", 0x15: "phmsbh", 0x1A: "pexeh", 0x1B: "prevh", 0x1C: "pmulth", 0x1D: "pdivbw", 0x1E: "pexew",
    0x1F: "prot3w",
}
MMI3 = {
    0x00: "pmadduw", 0x03: "psravw", 0x08: "pmthi", 0x09: "pmtlo", 0x0A: "pinteh", 0x0C: "pmultuw", 0x0D: "pdivuw",
    0x0E: "pcpyud", 0x12: "por", 0x13: "pnor", 0x1A: "pexch", 0x1B: "pcpyh", 0x1E: "pexcw",
}
COP0_CO = {0x01: "tlbr", 0x02: "tlbwi", 0x06: "tlbwr", 0x08: "tlbp", 0x18: "eret", 0x38: "ei", 0x39: "di"}
FPU_S = {
    0x00: "add.s", 0x01: "sub.s", 0x02: "mul.s", 0x03: "div.s", 0x04: "sqrt.s", 0x05: "abs.s", 0x06: "mov.s",
    0x07: "neg.s", 0x16: "rsqrt.s", 0x18: "adda.s", 0x19: "suba.s", 0x1A: "mula.s", 0x1C: "madd.s", 0x1D: "msub.s",
    0x1E: "madda.s", 0x1F: "msuba.s", 0x24: "cvt.w.s", 0x28: "max.s", 0x29: "min.s",
    0x30: "c.f.s", 0x32: "c.eq.s", 0x34: "c.lt.s", 0x36: "c.le.s",
}
# COP2 macro-mode "special1" (fn < 0x3C): fn -> mnemonic;  bc suffix handled by the 4-wide groups
_BC = "xyzw"
VU1 = {}
for _g, _n in enumerate(("vadd", "vsub", "vmadd", "vmsub", "vmax", "vmini", "vmul")):
    for _k in range(4):
        VU1[_g * 4 + _k] = _n + _BC[_k]
VU1.update({
    0x1C: "vmulq", 0x1D: "vmaxi", 0x1E: "vmuli", 0x1F: "vminii", 0x20: "vaddq", 0x21: "vmaddq", 0x22: "vaddi",
    0x23: "vmaddi", 0x24: "vsubq", 0x25: "vmsubq", 0x26: "vsubi", 0x27: "vmsubi", 0x28: "vadd", 0x29: "vmadd",
    0x2A: "vmul", 0x2B: "vmax", 0x2C: "vsub", 0x2D: "vmsub", 0x2E: "vopmsub", 0x2F: "vmini", 0x30: "viadd",
    0x31: "visub", 0x32: "viaddi", 0x34: "viand", 0x35: "vior", 0x38: "vcallms", 0x39: "vcallmsr",
})
# "special2" (fn 0x3C..0x3F): index = (sa << 2) | (fn & 3)
VU2 = {}
for _g, _n in enumerate(("vadda", "vsuba", "vmadda", "vmsuba")):
    for _k in range(4):
        VU2[_g * 4 + _k] = _n + _BC[_k]
for _k, _n in enumerate(("vitof0", "vitof4", "vitof12", "vitof15", "vftoi0", "vftoi4", "vftoi12", "vftoi15")):
    VU2[0x10 + _k] = _n
for _k in range(4):
    VU2[0x18 + _k] = "vmula" + _BC[_k]
VU2.update({
    0x1C: "vmulaq", 0x1D: "vabs", 0x1E: "vmulai", 0x1F: "vclipw", 0x20: "vaddaq", 0x21: "vmaddaq", 0x22: "vaddai",
    0x23: "vmaddai", 0x24: "vsubaq", 0x25: "vmsubaq", 0x26: "vsubai", 0x27: "vmsubai", 0x28: "vadda", 0x29: "vmadda",
    0x2A: "vmula", 0x2C: "vsuba", 0x2D: "vmsuba", 0x2E: "vopmula", 0x2F: "vnop", 0x30: "vmove", 0x31: "vmr32",
    0x34: "vlqi", 0x35: "vsqi", 0x36: "vlqd", 0x37: "vsqd", 0x38: "vdiv", 0x39: "vsqrt", 0x3A: "vrsqrt", 0x3B: "vwaitq",
    0x3C: "vmtir", 0x3D: "vmfir", 0x3E: "vilwr", 0x3F: "viswr", 0x40: "vrnext", 0x41: "vrget", 0x42: "vrinit", 0x43: "vrxor",
})


def vu2_index(w):
    return (((w >> 6) & 31) << 2) | (w & 3)


def mnemonic(w):
    op = w >> 26
    rs, rt, fn = (w >> 21) & 31, (w >> 16) & 31, w & 63
    if op == 0:
        return SPECIAL.get(fn, "?")
    if op == 1:
        return REGIMM.get(rt, "?")
    if op in PRIMARY:
        return PRIMARY[op]
    if op == 0x1C:
        sa = (w >> 6) & 31
        if fn == 0x08: return MMI0.get(sa, "?")
        if fn == 0x28: return MMI1.get(sa, "?")
        if fn == 0x09: return MMI2.get(sa, "?")
        if fn == 0x29: return MMI3.get(sa, "?")
        return MMI.get(fn, "?")
    if op == 0x10:  # COP0
        if rs == 0: return "mfc0"
        if rs == 4: return "mtc0"
        if rs == 8: return {0: "bc0f", 1: "bc0t", 2: "bc0fl", 3: "bc0tl"}.get(rt, "?")
        if rs == 16: return COP0_CO.get(fn, "?")
        return "?"
    if op == 0x11:  # COP1
        if rs == 0: return "mfc1"
        if rs == 2: return "cfc1"
        if rs == 4: return "mtc1"
        if rs == 6: return "ctc1"
        if rs == 8: return {0: "bc1f", 1: "bc1t", 2: "bc1fl", 3: "bc1tl"}.get(rt, "?")
        if rs == 16: return FPU_S.get(fn, "?")
        if rs == 20: return "cvt.s.w" if fn == 0x20 else "?"
        return "?"
    if op == 0x12:  # COP2
        if rs == 1: return "qmfc2"
        if rs == 2: return "cfc2"
        if rs == 5: return "qmtc2"
        if rs == 6: return "ctc2"
        if rs == 8: return {0: "bc2f", 1: "bc2t", 2: "bc2fl", 3: "bc2tl"}.get(rt, "?")
        if rs & 0x10:
            return VU2.get(vu2_index(w), "?") if fn >= 0x3C else VU1.get(fn, "?")
        return "?"
    return "?"


def decode(w):
    return Insn(w, w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31, w & 63, w & 0xFFFF,
                mnemonic(w))
