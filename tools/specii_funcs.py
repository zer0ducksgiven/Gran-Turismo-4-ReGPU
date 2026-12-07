#!/usr/bin/env python3
r"""Function discovery + jump-table recovery for a flattened EE image (milestone A1, steps 2-4).
Build time only.  Default target: build/specii/image.bin, the GT4 Online beta's game (ram.bin from
tools/core_beta_unpack.py on the beta's CORE.GT4): gt4pc-specii.exe is translated from it, and Spec II's
changes to it are interpreted at run time (tools/recomp_full.py).  --retail runs the same code on the retail
image and scores it against third_party/gt4-decomp/build/functions.csv (validation of the heuristics).

Outputs (build/specii/):  functions.csv (addr,size,name)  jumptables.json  coverage.txt  functions_notes.txt

Method
  1. Jump tables: every `jr rX` (X != ra) is traced backwards through a tiny constant propagator to its
     `lw rX, off(rB)`; the table base is the constant part of rB.  The bound comes from the preceding sltiu
     (exact), else the table is scanned while entries stay 4-aligned code addresses near the jr.
  2. Reachability: function starts come in tiers.
       tier 0  entry point + jal targets (found anywhere in the code range)
       tier 1  start of code after a function end (after `jr ra`/`j` + delay slot, once no earlier forward branch
               reaches it) -- the elf_diff.py rule
       tier 2  8-aligned code pointers stored in data (aligned words that point into code) that cannot be reached by
               fall-through
       tier 3  8-aligned lui/addiu|ori constants that form a code address and cannot be reached by fall-through
     Each function is flooded from its start along branches (both arms, delay slots), fall-through, jump-table
     targets and j targets that are not a known start.  A function's extent is the union of what it reaches;
     its size runs to the end of the extent plus trailing nop padding up to the next function.
  3. Gaps: code-range words reached by nothing and not nop padding are classified (valid-code orphan / data).
"""
import os, sys, struct, json, csv, re, bisect, argparse, collections, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from specii_common import *

M32 = 0xFFFFFFFF


def s16(x):
    return x - 0x10000 if x & 0x8000 else x


class Target:
    pass


def mk_target(name):
    T = Target()
    T.name = name
    if name == "specii":
        T.path = BUILD + "/image.bin"
        T.code = [(0x100000, 0x65FBBC)]
        T.data = [(0x65D5E0, 0x7341FC)]
        T.entry = 0x100008
        T.out = BUILD
    else:
        T.path = "D:/GT4/build/core/ram.bin"
        T.code = [(0x100000, 0x6163D0)]
        T.data = [(0x6163D0, 0x6D5E00)]
        T.entry = 0x100008
        T.out = BUILD + "/retail_check"
    return T


class Img:
    def __init__(self, T):
        self.T = T
        self.ram = open(T.path, "rb").read()
        self.mv = memoryview(self.ram).cast("I")
        self.code = T.code

    def w(self, a):
        return self.mv[a >> 2]

    def in_code(self, a):
        for lo, hi in self.code:
            if lo <= a < hi:
                return True
        return False

    def code_end(self, a):
        for lo, hi in self.code:
            if lo <= a < hi:
                return hi
        return None


def decode_flow(w):
    """classify an instruction word for flow analysis.
    returns (kind, extra): kind in
      'seq'    plain
      'br'     conditional branch (extra = (likely,))
      'b'      unconditional branch (beq r,r / bgez zero)
      'bal'    branch and link (bgezal $zero etc.): call
      'j'      j
      'jal'    jal
      'jr'     jr rs (extra = rs)
      'jalr'   jalr
      'stop'   break
    """
    op = w >> 26
    if op == 0:
        fn = w & 63
        if fn == 8: return "jr", (w >> 21) & 31
        if fn == 9: return "jalr", None
        if fn == 13: return "stop", None
        return "seq", None
    if op == 1:
        rt = (w >> 16) & 31
        rs = (w >> 21) & 31
        if rt in (0x10, 0x11, 0x12, 0x13): return "bal", None
        if rt in (0, 1, 2, 3):
            if rt == 1 and rs == 0: return "b", None
            return "br", rt in (2, 3)
        return "seq", None
    if op == 2: return "j", None
    if op == 3: return "jal", None
    if op in (4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17):
        if op == 4 and ((w >> 21) & 31) == ((w >> 16) & 31): return "b", None
        return "br", op >= 0x14
    if op in (0x10, 0x11, 0x12) and ((w >> 21) & 31) == 8:
        return "br", ((w >> 16) & 31) in (2, 3)
    return "seq", None


def branch_target(w, pc):
    return (pc + 4 + (s16(w & 0xFFFF) << 2)) & M32


def jump_target(w, pc):
    return ((pc + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)


# ------------------------------------------------------------------------------------------------ jump tables
DBG = False


class Val:
    """abstract value: c = known constant part, idx = adds an unknown (index-like) term, tab = loaded from a table at base"""
    __slots__ = ("c", "idx", "tab")

    def __init__(self, c=None, idx=False, tab=None):
        self.c = c; self.idx = idx; self.tab = tab


def trace_jr(im, jr_addr, maxback=48):
    """returns dict(base, bound, ...) or None.  Walks a straight window backward from the jr."""
    w0 = im.w(jr_addr)
    reg = (w0 >> 21) & 31

    def defining(pos, r):
        """address of the nearest instruction before pos that writes r, searching backward (linear text order)"""
        a = pos - 4
        lim = max(jr_addr - 4 * maxback, 0)
        while a >= lim:
            w = im.w(a)
            op = w >> 26
            rd = None
            if op == 0:
                fn = w & 63
                if fn in (0, 2, 3, 4, 6, 7, 0x10, 0x12, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2A, 0x2B, 0x0A, 0x0B, 0x2D, 0x2C, 0x14, 0x16, 0x17, 0x38, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F, 0x2E, 0x2F, 0x2D):
                    rd = (w >> 11) & 31
                elif fn == 9:
                    rd = (w >> 11) & 31
            elif op in (8, 9, 0xA, 0xB, 0xC, 0xD, 0xE, 0xF, 0x18, 0x19, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x37, 0x1E, 0x1A, 0x1B):
                rd = (w >> 16) & 31
            elif op == 3:
                rd = 31
            if rd == r:
                k, ex = decode_flow(im.w(a - 4))
                if not (k == "br" and ex):      # a branch-likely's delay slot is annulled on the fall-through path
                    return a
            a -= 4
        return None

    def ev(pos, r, depth=0):
        """value of register r just before address pos"""
        if r == 0:
            return Val(0)
        if depth > 10:
            return Val()
        a = defining(pos, r)
        if DBG: print("ev", hex(pos), r, "->", a and hex(a))
        if a is None:
            return Val()
        w = im.w(a)
        op = w >> 26
        rs = (w >> 21) & 31
        rt = (w >> 16) & 31
        rd = (w >> 11) & 31
        imm = w & 0xFFFF
        if op == 0x0F:
            return Val((imm << 16) & M32)
        if op in (9, 8):
            v = ev(a, rs, depth + 1)
            if v.c is not None:
                return Val((v.c + s16(imm)) & M32, v.idx, v.tab)
            return Val(None, v.idx, v.tab)
        if op == 0x0D:
            v = ev(a, rs, depth + 1)
            if v.c is not None:
                return Val(v.c | imm, v.idx, v.tab)
            return Val()
        if op == 0x23:  # lw rt, imm(rs)
            v = ev(a, rs, depth + 1)
            if v.c is not None and v.idx:
                return Val(None, False, (v.c + s16(imm)) & M32)
            return Val()
        if op == 0:
            fn = w & 63
            if fn in (0x21, 0x20, 0x25, 0x2D):  # addu / or (move)
                x = ev(a, rs, depth + 1)
                y = ev(a, rt, depth + 1)
                if x.tab is not None or y.tab is not None:
                    return Val()
                if x.c is not None and y.c is not None and not x.idx and not y.idx:
                    return Val((x.c + y.c) & M32)
                c = (x.c or 0) + (y.c or 0) if (x.c is not None or y.c is not None) else None
                if c is not None and (x.c is None or y.c is None or x.idx or y.idx):
                    return Val(c & M32, True)
                if x.c is not None and y.c is None:
                    return Val(x.c, True)
                if y.c is not None and x.c is None:
                    return Val(y.c, True)
                return Val(None, True)
            if fn in (0, 3, 2):  # shifts
                return Val(None, True)         # a shifted value is an index term, even if its source looked constant
            return Val()
        return Val()

    v = ev(jr_addr, reg)
    if v.tab is None:
        return None
    base = v.tab
    # bound: nearest sltiu/slti before the lw, whose result feeds a branch (we only look at the immediate)
    bound = None
    a = jr_addr - 4
    for k in range(maxback):
        w = im.w(a)
        if (w >> 26) in (0x0B, 0x0A) and True:
            # sltiu rt, rs, N
            bound = w & 0xFFFF
            if bound & 0x8000 and (w >> 26) == 0x0A:
                bound = None
            break
        a -= 4
        if a < jr_addr - 4 * maxback:
            break
    return dict(base=base, bound=bound)


def read_table(im, base, bound, jr_addr, lo_func_guess=None):
    """returns (targets, how).  bound is exact if given; otherwise scan while entries look like nearby code"""
    out = []
    if bound is not None and 0 < bound <= 4096:
        for i in range(bound):
            a = base + 4 * i
            if a + 4 > len(im.ram):
                return None, "table off image"
            t = im.w(a)
            out.append(t)
        return out, "sltiu"
    # scan: entries must be 4-aligned code addresses within +-0x8000 of the jr
    i = 0
    while True:
        a = base + 4 * i
        if a + 4 > len(im.ram):
            break
        t = im.w(a)
        if t & 3 or not im.in_code(t) or abs(t - jr_addr) > 0x8000:
            break
        out.append(t)
        i += 1
        if i > 4096:
            break
    return out, "scan"


def find_jump_tables(im):
    res = []
    unresolved = []
    for lo, hi in im.code:
        a = lo
        while a < hi:
            w = im.w(a)
            if (w & 0xFC1FFFFF) == 8 and ((w >> 21) & 31) != 31:
                tr = trace_jr(im, a)
                if tr is None:
                    unresolved.append(dict(jr=a, why="no table pattern (indirect jump through a register)"))
                else:
                    tg, how = read_table(im, tr["base"], tr["bound"], a)
                    if tg is None or len(tg) == 0:
                        unresolved.append(dict(jr=a, why="table unreadable", base=tr["base"]))
                    else:
                        res.append(dict(jr=a, base=tr["base"], count=len(tg), how=how, targets=tg))
            a += 4
    return res, unresolved


# ------------------------------------------------------------------------------------------------ discovery
NOP = 0


def is_term(w):
    """unconditional end of flow (jr, j, b): the next instruction after its delay slot is not reached by fall-through"""
    k, ex = decode_flow(w)
    return k in ("jr", "j", "b")


class Discover:
    def __init__(self, im, tables):
        self.im = im
        self.tables = {t["jr"]: t["targets"] for t in tables}
        self.jt_targets = set()
        for t in tables:
            self.jt_targets.update(t["targets"])
        self.owner = {}                 # word address -> function start
        self.funcs = {}                 # start -> dict(insns=set, tier, end)
        self.notes = collections.defaultdict(list)
        self.starts = set()             # all known starts (stop rule)
        self.tier = {}
        self.pending = set()
        self.rejected = {}              # start -> reason (looked like data)
        self.data_words = set()         # words flooded by a rejected start

    # ---- candidate sources
    def jal_targets(self):
        im = self.im
        out = collections.Counter()
        for lo, hi in im.code:
            for a in range(lo, hi, 4):
                w = im.w(a)
                if w >> 26 == 3:
                    t = (w & 0x3FFFFFF) << 2
                    if im.in_code(t):
                        out[t] += 1
        return out

    def data_code_pointers(self, data_ranges):
        im = self.im
        out = collections.defaultdict(list)
        for lo, hi in data_ranges:
            for a in range(lo & ~3, hi, 4):
                t = im.w(a)
                if t & 7 == 0 and im.in_code(t):
                    out[t].append(a)
        return out

    def lui_pairs(self):
        """code addresses built from lui + addiu/ori in the same basic stretch"""
        im = self.im
        out = collections.defaultdict(list)
        for lo, hi in im.code:
            a = lo
            while a < hi:
                w = im.w(a)
                if w >> 26 == 0x0F:
                    rt = (w >> 16) & 31
                    hi16 = (w & 0xFFFF) << 16
                    for k in range(1, 9):
                        b = a + 4 * k
                        if b >= hi:
                            break
                        x = im.w(b)
                        op = x >> 26
                        if op in (9, 0x0D) and ((x >> 21) & 31) == rt:
                            v = (hi16 + (s16(x & 0xFFFF) if op == 9 else (x & 0xFFFF))) & M32
                            if v & 7 == 0 and im.in_code(v):
                                out[v].append(b)
                            break
                        if ((x >> 16) & 31) == rt and op in (0x0F, 0x23, 0x09, 0x0D, 0x20, 0x24) and False:
                            break
                a += 4
        return out

    def after_return_starts(self, covered_fn):
        """the elf_diff rule applied to code nothing has reached yet"""
        im = self.im
        out = []
        for lo, hi in im.code:
            a = lo
            while a < hi:
                if a in self.owner or im.w(a) == 0:
                    a += 4
                    continue
                out.append(a)
                # skip to the end of this unreached run: the run ends at the first terminator + slot with no
                # forward branch reaching beyond (reuse the flood to find extent later); here just take the start
                # of the run and let the flood decide
                a = covered_fn(a)
        return out

    # ---- flood fill
    def flood(self, start, tier):
        im = self.im
        insns = set()
        slots = set()
        work = [start]
        notes = self.notes[start]
        while work:
            pc = work.pop()
            while True:
                if pc in insns:
                    break
                if not im.in_code(pc):
                    notes.append("flow leaves code at %08X" % pc)
                    break
                if pc != start and pc in self.starts:
                    notes.append("falls into function %08X" % pc)
                    break
                o = self.owner.get(pc)
                if o is not None and o != start:
                    notes.append("flow reaches %08X owned by %08X" % (pc, o))
                    break
                w = im.w(pc)
                if w == 0 and pc != start and pc not in slots and padding_run(im, pc):
                    notes.append("flow runs into nop padding at %08X" % pc)
                    break
                kind, ex = decode_flow(w)
                insns.add(pc)
                if kind == "seq" or kind == "stop":
                    pc += 4
                    continue
                # control transfer: the delay slot belongs to the function
                slot = pc + 4
                if im.in_code(slot):
                    insns.add(slot)
                    slots.add(slot)
                if kind in ("jal", "jalr", "bal"):
                    pc += 8
                    continue
                if kind == "br":
                    tgt = branch_target(w, pc)
                    self._edge(work, start, tgt, pc, "branch")
                    # branch-likely: slot annulled on fall-through but still part of the function
                    pc += 8
                    continue
                if kind == "b":
                    tgt = branch_target(w, pc)
                    self._edge(work, start, tgt, pc, "branch")
                    break
                if kind == "j":
                    tgt = jump_target(w, pc)
                    if tgt in self.starts and tgt != start:
                        break                      # tail call
                    if self.tail_candidate(tgt, pc, start):
                        self.pending.add(tgt)      # a j to code that is only ever tail-called: a new function
                        self.notes[start].append("tail call at %08X to new function %08X" % (pc, tgt))
                        break
                    self._edge(work, start, tgt, pc, "j")
                    break
                if kind == "jr":
                    if ex == 31:
                        break
                    tg = self.tables.get(pc)
                    if tg:
                        for t in tg:
                            self._edge(work, start, t, pc, "table")
                    break
        return insns

    def tail_candidate(self, tgt, pc, start):
        """a `j` whose target is outside the loop/switch structure of the function: the next function (j to pc+8) or
        an 8-aligned code address that fall-through cannot reach and that lies before the function start or beyond
        the jump (forward over a terminator)"""
        im = self.im
        if tgt == pc + 8:
            return True
        if tgt & 7 or not im.in_code(tgt):
            return False
        if tgt in self.jt_targets:
            return False
        if can_fall_into(im, tgt) or entry_reads_saved_reg(im, tgt):
            return False
        return tgt < start or tgt > pc

    def _edge(self, work, start, tgt, pc, how):
        if not self.im.in_code(tgt):
            self.notes[start].append("%s at %08X leaves code to %08X" % (how, pc, tgt))
            return
        if tgt in self.starts and tgt != start:
            self.notes[start].append("%s at %08X is a tail edge to function %08X" % (how, pc, tgt))
            return
        work.append(tgt)

    def reject_reason(self, insns):
        """None if the flooded words look like code; else why they are data (invalid R5900 words, pointer-table runs)"""
        im = self.im
        n = nbad = 0
        run = maxrun = 0
        for a in sorted(insns):
            w = im.w(a)
            if w == 0:
                run = 0
                continue
            n += 1
            if not (w >> 26 == 0x27 or ins(w, a).isValid()):     # lwu is valid on the R5900 though rabbitizer says no
                nbad += 1
            if w & 3 == 0 and 0x100000 <= w < 0x740000:
                run += 1
                maxrun = max(maxrun, run)
            else:
                run = 0
        if n and nbad >= 3 and nbad * 10 > n:
            return "%d of %d words are not valid R5900 instructions" % (nbad, n)
        if n and nbad * 4 > n:
            return "%d of %d words are not valid R5900 instructions" % (nbad, n)
        if maxrun >= 8:
            return "run of %d code-pointer-like words" % maxrun
        return None

    def add_function(self, start, tier):
        if start in self.funcs or start in self.rejected:
            return
        insns = self.flood(start, tier)
        why = self.reject_reason(insns) if insns else None
        if why:
            self.rejected[start] = why
            for a in insns:
                self.data_words.add(a)
            self.starts.discard(start)
            return
        for a in insns:
            self.owner.setdefault(a, start)
        self.funcs[start] = dict(insns=insns, tier=tier)
        self.starts.add(start)


def padding_run(im, pc):
    """pc starts >= 4 nops that are followed by something other than a branch: alignment padding, not a poll loop"""
    if not (im.w(pc + 4) == 0 and im.w(pc + 8) == 0 and im.w(pc + 12) == 0):
        return False
    a = pc + 16
    n = 0
    while im.w(a) == 0 and n < 64:
        a += 4
        n += 1
    k, _ = decode_flow(im.w(a))
    return k not in ("br", "b")


def drain_pending(D):
    while D.pending:
        T = D.pending.pop()
        if T in D.funcs:
            continue
        D.starts.add(T)
        D.tier[T] = 4
        D.add_function(T, 4)


CALLEE_SAVED = frozenset(list(range(16, 24)) + [30])


def entry_reads_saved_reg(im, T, maxn=24):
    """True if code from T reads a callee-saved register (s0-s7, fp) before writing it, other than to spill it to the
    stack: such code cannot be a function entry (it is a label in the middle of a function, e.g. a landing pad)."""
    written = set()
    pc = T
    for _ in range(maxn):
        w = im.w(pc)
        op = w >> 26
        rs = (w >> 21) & 31
        rt = (w >> 16) & 31
        rd = (w >> 11) & 31
        reads = []
        writes = []
        if op == 0:
            fn = w & 63
            if fn in (8, 9):
                reads = [rs]
                if fn == 9: writes = [rd]
            elif fn in (0, 2, 3):
                reads = [rt]; writes = [rd]
            elif fn in (0x10, 0x12):
                writes = [rd]
            elif fn in (0x11, 0x13):
                reads = [rs]
            elif fn in (0x18, 0x19, 0x1A, 0x1B):
                reads = [rs, rt]
            elif fn in (0x0C, 0x0D):
                pass
            else:
                reads = [rs, rt]; writes = [rd]
        elif op == 2:
            pass
        elif op == 3:
            writes = [31]
        elif op in (4, 5, 0x14, 0x15):
            reads = [rs, rt]
        elif op in (1, 6, 7, 0x16, 0x17):
            reads = [rs]
        elif op in (8, 9, 0xA, 0xB, 0xC, 0xD, 0xE, 0x18, 0x19, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x37, 0x1E):
            reads = [rs]; writes = [rt]
            if op in (0x22, 0x26): reads = [rs, rt]
        elif op == 0xF:
            writes = [rt]
        elif op in (0x28, 0x29, 0x2B, 0x3F, 0x1F, 0x2A, 0x2E, 0x2C, 0x2D):
            reads = [rs]
            if not (rs == 29 and rt in CALLEE_SAVED | {31}):     # a spill of a saved register to the stack is not a use
                reads.append(rt)
        elif op == 0x11 and rs == 4:     # mtc1
            reads = [rt]
        elif op == 0x11 and rs == 0:     # mfc1
            writes = [rt]
        elif op in (0x31, 0x39, 0x36, 0x3E, 0x32, 0x3A):
            reads = [rs]
        for r_ in reads:
            if r_ in CALLEE_SAVED and r_ not in written:
                return True
        for r_ in writes:
            written.add(r_)
        k, ex = decode_flow(w)
        if k in ("br", "b", "j", "jr", "bal"):
            break
        pc += 4
    return False


def can_fall_into(im, T):
    """True if the instruction stream before T can flow into T (T is not preceded by a terminator + slot / padding)"""
    a = T - 4
    # skip nop padding
    n = 0
    while a >= 0 and im.w(a) == 0 and n < 16:
        a -= 4
        n += 1
    if a < 0:
        return False
    w = im.w(a)
    if is_term(w):
        return False                    # terminator followed by nop slot (+padding)
    k, ex = decode_flow(im.w(a - 4))
    if k in ("jr", "j", "b") and not (im.w(a - 4) & 0xFC1FFFFF) == 0x03E00008 or (im.w(a - 4) == 0x03E00008):
        return False
    if is_term(im.w(a - 4)):
        return False                    # a is the delay slot
    return True


def discover(im, tables, data_ranges, entry, log=print):
    D = Discover(im, tables)
    jt = D.jt_targets
    t0 = D.jal_targets()
    dp = D.data_code_pointers(data_ranges)
    lp = D.lui_pairs()
    log("seeds: %d jal targets, %d data code pointers (8-aligned), %d lui-pair constants" % (len(t0), len(dp), len(lp)))
    cand0 = set(t0) | {entry}
    weak = {}
    for T, refs in dp.items():
        if T in cand0 or T in jt:
            continue
        if not can_fall_into(im, T) and not entry_reads_saved_reg(im, T):
            weak[T] = ("data", refs[0])
    for T, refs in lp.items():
        if T in cand0 or T in jt or T in weak:
            continue
        if not can_fall_into(im, T) and not entry_reads_saved_reg(im, T):
            weak[T] = ("lui", refs[0])
    log("weak seeds passing the fall-through filter: %d (data %d, lui %d)" %
        (len(weak), sum(1 for v in weak.values() if v[0] == "data"), sum(1 for v in weak.values() if v[0] == "lui")))
    D.weak = weak
    D.cand0 = cand0
    for T in cand0:
        D.starts.add(T)
        D.tier[T] = 0
    for T, (k, r) in weak.items():
        D.starts.add(T)
        D.tier[T] = 2 if k == "data" else 3
    D.drain = lambda: drain_pending(D)
    for T in sorted(D.starts):
        D.add_function(T, D.tier[T])
        drain_pending(D)
    D.tier1 = []
    # tier 1: code nothing reached and that lies outside every known extent (single ascending pass)
    ext = sorted((min(f["insns"]), max(f["insns"]) + 4) for f in D.funcs.values() if f["insns"])
    for lo, hi in im.code:
        a = lo
        k = bisect.bisect_right([e[0] for e in ext], a) - 1
        starts_ext = [e[0] for e in ext]
        while a < hi:
            if a in D.owner or a in D.data_words or im.w(a) == 0:
                a += 4
                continue
            k = bisect.bisect_right(starts_ext, a) - 1
            if k >= 0 and ext[k][0] <= a < ext[k][1]:
                a = ext[k][1]
                continue
            D.starts.add(a)
            D.tier[a] = 1
            D.add_function(a, 1)
            f = D.funcs.get(a)
            if f is not None:
                D.tier1.append(a)
            if f is None:
                D.tier.pop(a, None)
                a += 4
                continue
            e = (min(f["insns"]), max(f["insns"]) + 4)
            bisect.insort(ext, e)
            starts_ext = [x[0] for x in ext]
            a += 4
    return D


def extents(D, im):
    """sorted list of (start, code_end, next_start) with code_end = end of the reached instructions"""
    out = []
    for s, f in D.funcs.items():
        out.append((s, max(f["insns"]) + 4 if f["insns"] else s + 4))
    out.sort()
    return out


# ------------------------------------------------------------------------------------------------ outputs
def load_remap():
    """beta_addr -> (retail_addr, class, symbol) for identical / imm-only (skeleton) pieces"""
    out = {}
    p = SPECII + "/measure/remap.csv"
    if not os.path.exists(p):
        return out
    for r in csv.DictReader(open(p)):
        if r["class"] not in ("identical", "imm-only"):
            continue
        b = int(r["beta_addr"], 16)
        cand = (int(r["retail_addr"], 16), r["class"], r["symbol"])
        # prefer an identical piece with a symbol
        score = (r["class"] == "identical") + 2 * bool(r["symbol"])
        if b not in out or score > out[b][3]:
            out[b] = cand + (score,)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--retail", action="store_true")
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    T = mk_target("retail" if args.retail else "specii")
    out = args.out or T.out
    os.makedirs(out, exist_ok=True)
    im = Img(T)
    t0 = time.time()
    tables, unresolved = find_jump_tables(im)
    print("jump tables: %d recovered, %d unresolved jr" % (len(tables), len(unresolved)))
    D = discover(im, tables, T.data, T.entry)
    print("functions: %d" % len(D.funcs))

    # ---- extents, sizes
    empty = [s for s, f in D.funcs.items() if not f["insns"]]
    print("starts that were already inside another function's flow (dropped): %d" % len(empty))
    for s in empty:
        del D.funcs[s]
    starts = sorted(D.funcs)
    code_ends = {}
    for s in starts:
        ins = D.funcs[s]["insns"]
        code_ends[s] = max(ins) + 4
    # size = from the start to the end of the reached extent (inner gaps included) plus the nop padding that follows,
    # never past the next function start or the end of the code range.  Data after the last real function is not
    # part of any function.
    sizes = {}
    overlaps = []
    for i, s_ in enumerate(starts):
        hi = im.code_end(s_)
        nx = starts[i + 1] if i + 1 < len(starts) else hi
        nx = min(nx, hi)
        e = code_ends[s_]
        if e > nx:
            overlaps.append((s_, starts[i + 1]))
            e = nx
        while e < nx and im.w(e) == 0:
            e += 4
        sizes[s_] = e - s_
    # names
    remap = load_remap() if not args.retail else {}
    names = {}
    nmatch = nsym = 0
    for s in starts:
        r = remap.get(s)
        if r:
            nmatch += 1
            if r[2]:
                names[s] = "func_%08X / %s" % (r[0], r[2])
                nsym += 1
            else:
                names[s] = "func_%08X" % r[0]
        else:
            names[s] = "f_%08X" % s
    with open(out + "/functions.csv", "w", newline="") as f:
        f.write("addr,size,name\n")
        for s in starts:
            f.write("%08X,%d,%s\n" % (s, sizes[s], names[s]))
    with open(out + "/functions_info.csv", "w", newline="") as f:
        f.write("addr,size,code_bytes,tier,retail_addr,class\n")
        for s in starts:
            r = remap.get(s)
            f.write("%08X,%d,%d,%d,%s,%s\n" % (s, sizes[s], 4 * len(D.funcs[s]["insns"]), D.tier[s],
                                                "%08X" % r[0] if r else "", r[1] if r else ""))

    # ---- coverage over the code ranges
    covered = bytearray()
    cov_ranges = sorted((s_, s_ + sizes[s_]) for s_ in starts)
    tot_code = tot_reached = tot_pad = 0
    unreached_runs = []
    inner_nop = inner_other = 0
    inner_runs = []
    run_in = None
    for lo, hi in im.code:
        tot_code += (hi - lo) // 4
        # words inside function ranges
        idx = 0
        in_func = set()
        for a0, b0 in cov_ranges:
            if lo <= a0 < hi:
                for a in range(a0, b0, 4):
                    in_func.add(a)
        run = None
        for a in range(lo, hi, 4):
            if a in D.owner:
                tot_reached += 1
                continue
            if a in in_func:
                if im.w(a) == 0:
                    inner_nop += 1
                    tot_pad += 1
                else:
                    inner_other += 1
                    if run_in and run_in[1] + 4 == a:
                        run_in[1] = a
                    else:
                        if run_in: inner_runs.append(run_in)
                        run_in = [a, a]
                continue
            if im.w(a) == 0:
                tot_pad += 1
                if run:
                    unreached_runs.append(run); run = None
            else:
                if run is None:
                    run = [a, a]
                elif run[1] + 4 == a:
                    run[1] = a
                else:
                    unreached_runs.append(run); run = [a, a]
        if run:
            unreached_runs.append(run)
    if run_in:
        inner_runs.append(run_in)
    unreached_words = sum((b - a) // 4 + 1 for a, b in unreached_runs)
    tot_nop = tot_pad
    # relation notes
    note_kinds = collections.Counter()
    for s, ns in D.notes.items():
        for n in ns:
            k = re.sub(r"[0-9A-F]{8}", "X", n)
            note_kinds[k] += 1
    # tail edges per function pair
    # jump-table bookkeeping
    own = lambda a: D.owner.get(a)
    out_tables = []
    jt_bad = 0
    for t in tables:
        f = own(t["jr"])
        tg = t["targets"]
        inside = sum(1 for x in tg if own(x) == f)
        if inside != len(tg):
            jt_bad += 1
        out_tables.append(dict(jr="%08X" % t["jr"], func="%08X" % f if f is not None else None, base="%08X" % t["base"],
                               count=t["count"], bound=t["how"], targets=["%08X" % x for x in tg],
                               targets_in_function=inside))
    unres = []
    ra_copy_returns = []
    for u in unresolved:
        f = own(u["jr"])
        w = im.w(u["jr"])
        reg = (w >> 21) & 31
        kind = "indirect jump through a register (needs run-time dispatch)"
        # a `jr rX` is a plain return when every write to rX in the function is `move rX, ra` (ra saved across calls)
        if f is not None:
            writes = []
            for a in D.funcs[f]["insns"]:
                x = im.w(a)
                op = x >> 26
                dst = None
                if op == 0 and (x & 63) in (0x20, 0x21, 0x25, 0x2D, 0x2C, 0x24, 0x26, 0x27, 0x2A, 0x2B, 0, 2, 3, 4, 6, 7, 0x10, 0x12):
                    dst = (x >> 11) & 31
                elif op in (8, 9, 0xA, 0xB, 0xC, 0xD, 0xE, 0xF, 0x18, 0x19, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x37, 0x1E):
                    dst = (x >> 16) & 31
                if dst == reg:
                    ismove = op == 0 and (x & 63) in (0x21, 0x2D, 0x25) and ((x >> 21) & 31) == 31 and ((x >> 16) & 31) == 0
                    writes.append(ismove)
            if writes and all(writes):
                kind = "return through a copy of ra"
                ra_copy_returns.append(u["jr"])
        unres.append(dict(jr="%08X" % u["jr"], func="%08X" % f if f is not None else None, reg=RN_[reg],
                          kind=kind, why=u["why"], context=[dis1(im.w(b), b) for b in range(u["jr"] - 16, u["jr"] + 8, 4)]))
    json.dump(dict(tables=out_tables, unresolved=unres), open(out + "/jumptables.json", "w"), indent=1)
    # code pointers stored in data that do not point at a function start
    fs = set(starts)
    midptr = collections.Counter()
    midlist = []
    for lo, hi in T.data:
        for a in range(lo & ~3, hi, 4):
            t = im.w(a)
            if t & 3 == 0 and im.in_code(t) and t not in fs and t != 0:
                if t in D.jt_targets:
                    midptr["jump-table entry"] += 1
                else:
                    midptr["other (landing pad / label / non-8-aligned thunk)"] += 1
                    midlist.append((a, t))

    lines = []
    P = lines.append
    P("# coverage (%s)" % T.name)
    P("code ranges: %s" % ", ".join("%08X-%08X (%d bytes)" % (lo, hi, hi - lo) for lo, hi in im.code))
    P("code bytes total            : %d" % (4 * tot_code))
    P("  reached by a function     : %d (%.2f%%)" % (4 * tot_reached, 100.0 * tot_reached / tot_code))
    P("  nop padding               : %d (inside function ranges %d, between/before functions %d)" % (4 * tot_nop, 4 * inner_nop, 4 * (tot_nop - inner_nop)))
    P("  dead/EH-pad code inside function ranges (reached by nothing, non-nop): %d bytes in %d blocks" % (4 * inner_other, len(inner_runs)))
    P("  data outside functions (not code): %d bytes in %d runs (listed below)" % (4 * unreached_words, len(unreached_runs)))
    P("  accounted: %d of %d bytes" % (4 * (tot_reached + tot_nop + inner_other + unreached_words), 4 * tot_code))
    P("functions                   : %d (tier 0 jal/entry %d, tier 1 unreached code %d, tier 2 data pointer %d, tier 3 lui constant %d, tier 4 tail-call target %d)" %
      (len(starts), *[sum(1 for s in starts if D.tier[s] == t) for t in (0, 1, 2, 3, 4)]))
    P("function size bytes (sum)   : %d" % sum(sizes.values()))
    P("function ranges that overlap the next function: %d" % len(overlaps))
    P("jump tables                 : %d recovered (%d entries), %d with a target outside the jr's function" %
      (len(tables), sum(t["count"] for t in tables), jt_bad))
    P("jr through register, not a table: %d (%d are returns through a copy of ra, %d need run-time dispatch)" %
      (len(unresolved), len(ra_copy_returns), len(unresolved) - len(ra_copy_returns)))
    P("aligned code pointers in data that are not function starts: %s" % dict(midptr))
    P("")
    P("flow notes (kind: count):")
    for k, v in note_kinds.most_common():
        P("  %6d  %s" % (v, k))
    P("")
    P("function ranges overlapping the next function (flow reaches into another function):")
    for a_, b_ in overlaps:
        P("  %08X runs into %08X" % (a_, b_))
    P("")
    P("data runs outside functions (non-nop words no function reaches):")
    for a, b in unreached_runs[:200]:
        P("  %08X-%08X (%d words)" % (a, b + 4, (b - a) // 4 + 1))
    P("")
    P("blocks inside function ranges that nothing reaches (C++ EH landing pads / dead code):")
    for a, b in inner_runs[:400]:
        P("  %08X-%08X (%d words)  in function %08X" % (a, b + 4, (b - a) // 4 + 1, max(x for x in starts if x <= a)))
    with open(out + "/functions_notes.txt", "w") as f:
        f.write("# per-function flow anomalies (specii_funcs.py)\n# rejected starts (looked like data):\n")
        for a, why in sorted(D.rejected.items()):
            f.write("rejected %08X  %s\n" % (a, why))
        f.write("\n# notes\n")
        for s_ in sorted(D.notes):
            for n in D.notes[s_]:
                if s_ in D.funcs and "tail call at" not in n:
                    f.write("%08X  %s\n" % (s_, n))
    open(out + "/coverage.txt", "w").write("\n".join(lines) + "\n")
    print("\n".join(lines[:16]))
    print("named from retail: %d matched, %d with symbol" % (nmatch, nsym))
    print("done in %.1fs" % (time.time() - t0))


RN_ = ["zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
       "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"]

if __name__ == "__main__":
    main()
