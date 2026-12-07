#!/usr/bin/env python3
r"""Spec II hook analysis (milestone A1, step 1).  Build time only.

gt4pc-specii.exe is no longer translated from this tool's output: it is built from the GT4 Online beta's
own image (tools/recomp_full.py), and Spec II's changes are interpreted at run time.  This tool remains for
analysing the hook; its patched image goes to build/specii/specii_image.bin, not the build's image.bin.

Flattens D:/GT4_specii/specii/SCUS_974.36 (PT_LOADs, later segment wins, bss zeroed) into
build/specii/specii_image.bin (32 MB, address == offset), then runs the Spec II start-up hook installer
(0x68A480; crt0's jal at 0x1001E8 reaches it through 0x68A768) in a small offline MIPS evaluator.
Every store is recorded.  Stores that land in game code (0x100000-0x65FBBC) or in the hook module's own
code are APPLIED to specii_image.bin; stores that land in data stay run-time behaviour (the translated hook
code performs them) and are only listed.

Outputs (build/specii/):  specii_image.bin  hook_patches.txt  hook_trace.txt (taint / external-call report)
Usage: py -3 tools/specii_image.py [--run-orig]     (--run-orig: also execute func_5E3AA8 instead of skipping it)

The evaluator follows the real concrete execution.  Taint tracking marks every value that came from
somewhere the evaluator cannot know at build time (a read of game data/bss, the result of a call into game
code that is not evaluated); a branch, a store address or a patched value that depends on taint is reported."""
import os, struct, sys, argparse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from specii_common import *

M32 = 0xFFFFFFFF
M64 = 0xFFFFFFFFFFFFFFFF
RN = ["zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
      "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"]
STACK_TOP = 0x01FFFF00
SENTINEL = 0xDEAD0000


def s32(x):
    x &= M32
    return x - (1 << 32) if x & 0x80000000 else x


def s16(x):
    x &= 0xFFFF
    return x - 0x10000 if x & 0x8000 else x


class Stop(Exception):
    pass


class Cpu:
    def __init__(self, ram, orig, skip_calls, notes):
        self.ram = ram            # working memory (bytearray)
        self.orig = orig          # pristine image, to tell "initialised data" from runtime state
        self.r = [0] * 32
        self.t = [None] * 32      # taint reason per register or None
        self.mem_taint = {}       # word address -> reason (stack / written memory)
        self.f = [0] * 32         # float regs, raw 32-bit
        self.stores = []          # (pc, addr, size, val, old, taint)
        self.reads_ext = {}       # addr -> (pc, kind)
        self.ext_calls = []       # (pc, target, how)
        self.skip_calls = skip_calls
        self.notes = notes
        self.hi = self.lo = 0
        self.fcc = 0
        self.steps = 0
        self.cs = []              # call-site stack (pcs of the active jal/jalr)

    # ---------------------------------------------------------------- memory
    def rd(self, addr, size, pc):
        addr &= M32
        if addr + size > len(self.ram):
            raise Stop("read outside RAM %08X at %08X" % (addr, pc))
        v = int.from_bytes(self.ram[addr:addr + size], "little")
        taint = self.mem_taint.get(addr & ~3)
        if STACK_TOP - 0x10000 <= addr <= STACK_TOP:
            return v, taint
        if HOOK_LO <= addr < HOOK_HI and addr not in self.written_hook:
            return v, taint                      # the hook's own initialised data/code
        if CODE_LO <= addr < CODE_HI:
            return v, taint                      # reading game code (patch bookkeeping), image value is exact
        if DATA_LO <= addr < DATA_HI and addr not in self.written_hook:
            # initialised game data/rodata read before anything wrote it: the ELF value is NOT necessarily the
            # run-time value (the game may have changed it before the hook ran). Report, taint unless read-only.
            self.reads_ext.setdefault(addr, (pc, "game data (ELF value used)"))
            return v, taint or ("data@%08X" % addr)
        if addr in self.written_hook:
            return v, taint
        self.reads_ext.setdefault(addr, (pc, "runtime memory"))
        return v, taint or ("mem@%08X" % addr)

    written_hook = set()

    def wr(self, addr, size, val, pc, taint):
        addr &= M32
        old = int.from_bytes(self.ram[addr:addr + size], "little")
        val &= (1 << (8 * size)) - 1
        self.ram[addr:addr + size] = val.to_bytes(size, "little")
        if STACK_TOP - 0x10000 <= addr <= STACK_TOP:
            for a in range(addr & ~3, addr + size, 4):
                if taint:
                    self.mem_taint[a] = taint
                else:
                    self.mem_taint.pop(a, None)
            return
        for a in range(addr, addr + size):
            self.written_hook.add(a)
        for a in range(addr & ~3, addr + size, 4):
            if taint:
                self.mem_taint[a] = taint
            else:
                self.mem_taint.pop(a, None)
        self.stores.append((pc, addr, size, val, old, taint, tuple(self.cs)))

    # ---------------------------------------------------------------- run
    def setr(self, i, v, t=None):
        if i:
            self.r[i] = v & M64
            self.t[i] = t

    def call_external(self, pc, target, how):
        self.ext_calls.append((pc, target, how))
        # unknown callee: v0/v1 become taint, caller-saved regs are clobbered
        for i in (2, 3):
            self.r[i] = 0
            self.t[i] = "ret(%08X)" % target
        for i in (8, 9, 10, 11, 12, 13, 14, 15, 24, 25):
            self.t[i] = "clobber(%08X)" % target

    def run(self, start, max_steps=2_000_000):
        pc = start
        self.r[29] = STACK_TOP
        self.r[31] = SENTINEL
        self.r[28] = GP
        depth = 0
        while True:
            if pc == SENTINEL:
                return
            self.steps += 1
            if self.steps > max_steps:
                raise Stop("step limit")
            if not (HOOK_LO <= pc < HOOK_HI or CODE_LO <= pc < CODE_HI):
                raise Stop("pc outside code %08X" % pc)
            w = struct.unpack_from("<I", self.ram, pc)[0]
            npc = self.exec(pc, w)
            # npc: (target, is_branch_with_delay) handled inside exec through delay slot execution
            pc = npc

    def exec_slot(self, pc):
        w = struct.unpack_from("<I", self.ram, pc)[0]
        res = self.exec(pc, w, in_slot=True)
        return res

    def exec(self, pc, w, in_slot=False):
        r, t = self.r, self.t
        op = w >> 26
        rs = (w >> 21) & 31
        rt = (w >> 16) & 31
        rd = (w >> 11) & 31
        sa = (w >> 6) & 31
        fn = w & 63
        imm = w & 0xFFFF
        simm = s16(imm)
        nxt = pc + 4
        tt = lambda *rr: next((t[x] for x in rr if x and t[x]), None)

        def branch(cond, ctaint, likely=False):
            target = (pc + 4 + (simm << 2)) & M32
            if ctaint:
                self.notes.append("TAINTED BRANCH at %08X on %s (taken=%s)" % (pc, ctaint, cond))
            if cond:
                self.exec_slot(pc + 4)
                return target
            if likely:
                return pc + 8
            self.exec_slot(pc + 4)
            return pc + 8

        if w == 0:
            return nxt
        if op == 0:
            if fn == 0x00: self.setr(rd, s32((r[rt] << sa) & M32), t[rt])
            elif fn == 0x02: self.setr(rd, s32((r[rt] & M32) >> sa), t[rt])
            elif fn == 0x03: self.setr(rd, s32(r[rt]) >> sa, t[rt])
            elif fn == 0x04: self.setr(rd, s32((r[rt] << (r[rs] & 31)) & M32), tt(rs, rt))
            elif fn == 0x06: self.setr(rd, s32((r[rt] & M32) >> (r[rs] & 31)), tt(rs, rt))
            elif fn == 0x07: self.setr(rd, s32(r[rt]) >> (r[rs] & 31), tt(rs, rt))
            elif fn == 0x08:  # jr
                tgt = r[rs] & M32
                if t[rs] and not (rs == 31):
                    self.notes.append("TAINTED jr at %08X (%s)" % (pc, t[rs]))
                self.exec_slot(pc + 4)
                if self.cs and tgt == self.cs[-1] + 8:
                    self.cs.pop()
                return tgt
            elif fn == 0x09:  # jalr
                tgt = r[rs] & M32
                ttn = t[rs]
                self.exec_slot(pc + 4)
                return self.do_call(pc, tgt, rd, ttn, "jalr")
            elif fn == 0x0A:
                if r[rt] == 0: self.setr(rd, r[rs], t[rs])
            elif fn == 0x0B:
                if r[rt] != 0: self.setr(rd, r[rs], t[rs])
            elif fn == 0x10: self.setr(rd, self.hi)
            elif fn == 0x12: self.setr(rd, self.lo)
            elif fn == 0x11: self.hi = r[rs]
            elif fn == 0x13: self.lo = r[rs]
            elif fn in (0x18, 0x19):
                p = s32(r[rs]) * s32(r[rt]) if fn == 0x18 else (r[rs] & M32) * (r[rt] & M32)
                self.lo = s32(p & M32) & M64
                self.hi = s32((p >> 32) & M32) & M64
                if rd: self.setr(rd, self.lo, tt(rs, rt))
            elif fn in (0x1A, 0x1B):
                a, b = (s32(r[rs]), s32(r[rt])) if fn == 0x1A else (r[rs] & M32, r[rt] & M32)
                if b:
                    q = abs(a) // abs(b) * (1 if (a < 0) == (b < 0) else -1)
                    self.lo = s32(q) & M64
                    self.hi = s32(a - q * b) & M64
            elif fn in (0x20, 0x21): self.setr(rd, s32(r[rs] + r[rt]), tt(rs, rt))
            elif fn in (0x22, 0x23): self.setr(rd, s32(r[rs] - r[rt]), tt(rs, rt))
            elif fn == 0x24: self.setr(rd, r[rs] & r[rt], tt(rs, rt))
            elif fn == 0x25: self.setr(rd, r[rs] | r[rt], tt(rs, rt))
            elif fn == 0x26: self.setr(rd, r[rs] ^ r[rt], tt(rs, rt))
            elif fn == 0x27: self.setr(rd, ~(r[rs] | r[rt]) & M64, tt(rs, rt))
            elif fn == 0x2A: self.setr(rd, int(s32(r[rs]) < s32(r[rt])), tt(rs, rt))
            elif fn == 0x2B: self.setr(rd, int((r[rs] & M32) < (r[rt] & M32)), tt(rs, rt))
            elif fn in (0x2D, 0x2C): self.setr(rd, (r[rs] + r[rt]) & M64, tt(rs, rt))
            elif fn == 0x0F: pass  # sync
            else: raise Stop("unhandled SPECIAL %08X at %08X (%s)" % (w, pc, dis1(w, pc)))
            return nxt
        if op == 1:
            v = s32(r[rs])
            c = {0: v < 0, 1: v >= 0, 2: v < 0, 3: v >= 0}.get(rt)
            if c is None: raise Stop("unhandled REGIMM %08X at %08X" % (w, pc))
            return branch(c, t[rs] if rs else None, likely=rt in (2, 3))
        if op == 2:
            tgt = ((pc + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            self.exec_slot(pc + 4)
            return tgt
        if op == 3:
            tgt = ((pc + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            self.exec_slot(pc + 4)
            return self.do_call(pc, tgt, 31, None, "jal")
        if op in (4, 0x14): return branch((r[rs] & M32) == (r[rt] & M32), tt(rs, rt), op == 0x14)
        if op in (5, 0x15): return branch((r[rs] & M32) != (r[rt] & M32), tt(rs, rt), op == 0x15)
        if op in (6, 0x16): return branch(s32(r[rs]) <= 0, tt(rs), op == 0x16)
        if op in (7, 0x17): return branch(s32(r[rs]) > 0, tt(rs), op == 0x17)
        if op in (8, 9): self.setr(rt, s32(r[rs] + simm), t[rs])
        elif op == 0x18 or op == 0x19: self.setr(rt, (r[rs] + simm) & M64, t[rs])
        elif op == 0x0A: self.setr(rt, int(s32(r[rs]) < simm), t[rs])
        elif op == 0x0B: self.setr(rt, int((r[rs] & M32) < (simm & M32)), t[rs])
        elif op == 0x0C: self.setr(rt, r[rs] & imm, t[rs])
        elif op == 0x0D: self.setr(rt, r[rs] | imm, t[rs])
        elif op == 0x0E: self.setr(rt, r[rs] ^ imm, t[rs])
        elif op == 0x0F: self.setr(rt, s32(imm << 16))
        elif op == 0x11:  # COP1
            if rs == 0: self.setr(rt, s32(self.f[rd]))                    # mfc1
            elif rs == 4: self.f[rd] = r[rt] & M32                        # mtc1
            else: raise Stop("unhandled COP1 %08X at %08X (%s)" % (w, pc, dis1(w, pc)))
        elif op == 0x31:  # lwc1
            a = (r[rs] + simm) & M32
            v, tn = self.rd(a, 4, pc)
            self.f[rt] = v
        elif op == 0x39:  # swc1
            a = (r[rs] + simm) & M32
            self.wr(a, 4, self.f[rt], pc, t[rs])
        elif op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x37, 0x27, 0x1E):
            a = (r[rs] + simm) & M32
            size = {0x20: 1, 0x24: 1, 0x21: 2, 0x25: 2, 0x23: 4, 0x27: 4, 0x37: 8, 0x1E: 16}[op]
            v, tn = self.rd(a, size, pc)
            if t[rs]:
                tn = tn or ("addr:" + t[rs])
            if op == 0x20: v = (v ^ 0x80) - 0x80
            elif op == 0x21: v = (v ^ 0x8000) - 0x8000
            elif op == 0x23: v = s32(v)
            elif op == 0x1E: v &= M64
            self.setr(rt, v & M64, tn)
        elif op in (0x28, 0x29, 0x2B, 0x3F, 0x1F):
            a = (r[rs] + simm) & M32
            size = {0x28: 1, 0x29: 2, 0x2B: 4, 0x3F: 8, 0x1F: 16}[op]
            if t[rs] and not (a >= STACK_TOP - 0x10000):
                self.notes.append("TAINTED store address at %08X (%s)" % (pc, t[rs]))
            self.wr(a, size, r[rt] & ((1 << (8 * size)) - 1) if size <= 8 else r[rt], pc, t[rt])
        else:
            raise Stop("unhandled op %08X at %08X (%s)" % (w, pc, dis1(w, pc)))
        return nxt

    def do_call(self, pc, tgt, link_reg, ttaint, how):
        ret = pc + 8
        if ttaint:
            self.notes.append("TAINTED call target at %08X (%s)" % (pc, ttaint))
        if HOOK_LO <= tgt < HOOK_HI and tgt not in self.skip_calls:
            self.setr(link_reg, ret)
            self.cs.append(pc)
            return tgt
        # outside the hook: external call, not evaluated
        self.call_external(pc, tgt, how)
        self.setr(link_reg, ret)
        return ret


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--run-orig", action="store_true")
    args = ap.parse_args()
    os.makedirs(BUILD, exist_ok=True)
    ram, entry, segs = load_elf()
    orig = bytes(ram)
    notes = []
    cpu = Cpu(ram, orig, set(), notes)
    # first evaluate the installer: 0x68A480
    try:
        cpu.run(0x68A480)
        status = "completed (returned to caller)"
    except Stop as e:
        status = "STOPPED: %s" % e
    print(status, "steps", cpu.steps)

    # ---- classify stores
    final = {}
    for pc, addr, size, val, old, taint, cs in cpu.stores:
        final.setdefault((addr, size), []).append((pc, val, old, taint))
    code_w, hook_w, data_w = [], [], []
    for pc, addr, size, val, old, taint, cs in cpu.stores:
        rec = (pc, addr, size, val, old, taint, cs)
        if CODE_LO <= addr < CODE_HI: code_w.append(rec)
        elif HOOK_LO <= addr < HOOK_HI: hook_w.append(rec)
        else: data_w.append(rec)
    lines = []
    lines.append("# Spec II hook installer patches (offline evaluator, specii_image.py)")
    lines.append("# evaluator status: %s; %d instructions executed; %d stores recorded" % (status, cpu.steps, len(cpu.stores)))
    lines.append("# columns: call-site of the helper in the installer  addr  size  old  new  | disasm before | disasm after | taint")
    lines.append("")
    lines.append("== CODE-RANGE writes (applied to specii_image.bin): %d ==" % len(code_w))
    out = bytearray(orig)
    for pc, addr, size, val, old, taint, cs in code_w:
        before = ""
        after = ""
        if size == 4:
            ow = struct.unpack_from("<I", orig, addr)[0]
            before = dis1(ow, addr); after = dis1(val, addr)
        lines.append("%08X  %08X  %d  %08X  %08X  | %s | %s | %s" % (cs[0] if cs else pc, addr, size, old, val, before, after, taint or "-"))
    # apply: final state of those bytes comes from the evaluator memory (store order preserved)
    for lo, hi in ((CODE_LO, CODE_HI), (HOOK_LO, HOOK_HI)):
        pass
    for pc, addr, size, val, old, taint, cs in code_w + hook_w:
        out[addr:addr + size] = val.to_bytes(size, "little")
    lines.append("")
    lines.append("== HOOK-MODULE writes (inside 0x68A480-0x68D14C; applied only if code, see below): %d ==" % len(hook_w))
    for pc, addr, size, val, old, taint, cs in hook_w:
        lines.append("%08X  %08X  %d  %08X  %08X  | taint %s" % (cs[0] if cs else pc, addr, size, old, val, taint or "-"))
    lines.append("")
    lines.append("== DATA / bss writes (NOT applied: run-time behaviour of the translated hook): %d ==" % len(data_w))
    for pc, addr, size, val, old, taint, cs in data_w:
        lines.append("%08X  %08X  %d  %08X  %08X  | taint %s" % (cs[0] if cs else pc, addr, size, old, val, taint or "-"))
    lines.append("")
    lines.append("== calls into game code that were NOT evaluated (%d) ==" % len(cpu.ext_calls))
    for pc, tgt, how in cpu.ext_calls:
        lines.append("%08X  %s -> %08X" % (pc, how, tgt))
    lines.append("")
    lines.append("== evaluator notes: %d ==" % len(notes))
    lines += notes
    lines.append("")
    lines.append("== reads of memory outside the hook's own data (first read of each, %d) ==" % len(cpu.reads_ext))
    for a, (pc, k) in sorted(cpu.reads_ext.items()):
        lines.append("%08X  at pc %08X  %s" % (a, pc, k))
    open(BUILD + "/hook_patches.txt", "w").write("\n".join(lines) + "\n")
    open(BUILD + "/specii_image.bin", "wb").write(out)
    executed = set(cs[-1] for pc, addr, size, val, old, taint, cs in cpu.stores if cs)
    inv = write_inventory(orig, bytes(out), executed)
    print("static helper call sites: %d (code-constant %d at %d distinct addresses, data %d, dynamic %d)" % inv)
    print("code writes %d, hook-range writes %d, data writes %d, external calls %d, notes %d" %
          (len(code_w), len(hook_w), len(data_w), len(cpu.ext_calls), len(notes)))



# ------------------------------------------------------------------------------------------------ static inventory
HELPERS = {0x68A7E4: "word", 0x68A918: "word", 0x68A794: "jal", 0x68A814: "float", 0x68A84C: "j", 0x68A89C: "nop(0)",
           0x68A8DC: "half", 0x68A950: "j+nop"}


def const_before(ram, pc, reg, depth=0):
    """constant value of reg just before pc, searching backward in straight text order (lui/ori/addiu/move only)"""
    if reg == 0:
        return 0
    a = pc - 4
    for _ in range(40):
        if a < HOOK_LO:
            return None
        w = struct.unpack_from("<I", ram, a)[0]
        op = w >> 26
        rs = (w >> 21) & 31
        rt = (w >> 16) & 31
        rd = (w >> 11) & 31
        imm = w & 0xFFFF
        if op == 0x0F and rt == reg:
            return (imm << 16) & M32
        if op in (9, 0x0D) and rt == reg:
            b = const_before(ram, a, rs, depth + 1)
            if b is None:
                return None
            return (b + s16(imm)) & M32 if op == 9 else (b | imm)
        if op == 0 and (w & 63) in (0x21, 0x2D, 0x25) and rd == reg and ((w >> 16) & 31) == 0:
            return const_before(ram, a, rs, depth + 1)
        if op in (0x23, 0x20, 0x24, 0x21, 0x25) and rt == reg:
            return None
        if op == 0 and rd == reg and (w & 63) not in (8, 9):
            return None
        if op == 3:      # call: stop at the previous call (its delay slot was already scanned)
            return None
        a -= 4
    return None


def static_inventory(ram_final, orig, executed_targets):
    rows = []
    for a in range(HOOK_LO, 0x68CDC8, 4):
        w = struct.unpack_from("<I", ram_final, a)[0]
        if w >> 26 != 3:
            continue
        tgt = (w & 0x3FFFFFF) << 2
        if tgt not in HELPERS:
            continue
        kind = HELPERS[tgt]
        a0 = const_before(ram_final, a, 4)
        a1 = const_before(ram_final, a, 5)
        rows.append((a, kind, a0, a1))
    return rows


def write_inventory(orig, final, executed_targets):
    rows = static_inventory(orig, orig, executed_targets)
    lines = ["# Spec II hook: every static call of a code/data patch helper in the hook module (specii_image.py)",
             "# call_site  helper  target  value  in_code  executed_by_installer  | original code at target",
             "# (target/value 'dyn' = not a build-time constant; such sites are the run-time toggles' business)"]
    n_code = n_data = n_dyn = 0
    tg_code = set()
    for a, kind, a0, a1 in rows:
        inc = a0 is not None and CODE_LO <= a0 < CODE_HI
        if a0 is None:
            n_dyn += 1
        elif inc:
            n_code += 1
            tg_code.add(a0)
        else:
            n_data += 1
        if kind == "nop(0)":
            val = 0
        elif kind in ("jal", "j", "j+nop"):
            val = a1
        else:
            val = a1
        old = ""
        if a0 is not None and CODE_LO <= a0 < CODE_HI and a0 % 4 == 0:
            ow = struct.unpack_from("<I", orig, a0)[0]
            old = dis1(ow, a0)
        ex = "yes" if a in executed_targets else "no"
        lines.append("%08X  %-7s %s  %s  %s  %s  | %s" % (a, kind, "%08X" % a0 if a0 is not None else "dyn",
                                                    "%08X" % val if val is not None else "dyn", "code" if inc else "data",
                                                    ex, old))
    lines.append("")
    lines.append("# %d call sites: %d with a constant target in game code (%d distinct addresses), %d in data, %d dynamic" %
                 (len(rows), n_code, len(tg_code), n_data, n_dyn))
    open(BUILD + "/hook_runtime_patches.txt", "w").write("\n".join(lines) + "\n")
    return len(rows), n_code, len(tg_code), n_data, n_dyn


if __name__ == "__main__":
    main()
