#!/usr/bin/env python3
"""Indirect (vtable) calls in the native game code whose argument list does not line up with the
function the slot holds. The port is 32-bit x86 cdecl: arguments go on the stack by position, so a
call that passes (self, flag, t) to a callee defined (self, t) hands it the flag as t (46a0745: the
race lights pass). A float where the callee wants an int (or the reverse) only moves bits, but a
shifted, missing or 8-byte argument, or a float return read as an int, is a bug.

Vtables: every one (secondary ones too) starts with an entry pointing at a __tf function; entries
are {s16 delta, s16 0, u32 fn}. A call site's slot offset can be served by many vtables of unrelated
classes, so each site lists the candidates whose definition disagrees, grouped by vtable; whether
the object can be of that class needs a look at the caller.

Usage: py -3 tools/check_indirect_calls.py [--json out.json] [--all]
       py -3 tools/check_indirect_calls.py --mips   (each call's arg counts vs the registers the MIPS sets for it)
       py -3 tools/check_indirect_calls.py --slot 0x3F0 [--class RacePS2Base]   (what each vtable holds there)
       py -3 tools/check_indirect_calls.py --sig NAME                           (a function's native definition)"""
import json, re, struct, sys, pathlib, collections

ROOT = pathlib.Path(__file__).resolve().parent.parent
OVR = ROOT / 'src/game/override'
DEC = ROOT / 'build/game/src'
RUN = ROOT / 'src/game/runtime'

syms, a2n = {}, collections.defaultdict(list)
for l in open(ROOT / 'third_party/gt4-decomp/config/symbol_addrs.txt'):
    m = re.match(r'(\w+) = 0x([0-9A-Fa-f]+);', l)
    if m:
        syms.setdefault(m.group(1), int(m.group(2), 16))
        a2n[int(m.group(2), 16)].append(m.group(1))
ram = (ROOT / 'build/core/ram.bin').read_bytes()
ftab = open(ROOT / 'build/game/gen/functable.c').read()
native_name = {}  # PS2 address -> the native symbol the functable links
idx = {m.group(1): m.group(2) for m in re.finditer(r'extern void (gt4f_\d+)\(void\) __asm__\("_(\w+)"\)', ftab)}
for m in re.finditer(r'\{ 0x([0-9A-F]{8})u, (gt4f_\d+) \}', ftab):
    native_name[int(m.group(1), 16)] = idx.get(m.group(2))
funcs = set(native_name)
for _a, _n in native_name.items():     # native-only names (MCarGarage__canTune ...) by their PS2 address
    if _n:
        syms.setdefault(_n, _a)
tf = {a for a, ns in a2n.items() if any(n.endswith('__tf') for n in ns)}

# ---- vtables ----
DATA0, DATA1 = 0x0065A000, 0x0068B000
starts = []
for a in range(DATA0, DATA1, 4):
    d, i, fn = struct.unpack_from('<hhI', ram, a)
    if i == 0 and fn in tf and -0x10000 < d <= 0:
        starts.append((a, d, fn))
vtables = []
for k, (a, d, fn) in enumerate(starts):
    end = starts[k + 1][0] if k + 1 < len(starts) else a + 8
    n = 0
    while a + 8 * (n + 1) <= end:
        dd, ii, f = struct.unpack_from('<hhI', ram, a + 8 * n)
        if f not in funcs and f != 0:
            break
        n += 1
    cls = [x for x in a2n[fn] if x.endswith('__tf')][0][:-4]
    vtables.append({'addr': a, 'class': cls, 'delta': d, 'n': n})

# inheritance families: vtables that hold the same function at the same slot (beyond the first
# few, which are shared library ones) are of one hierarchy
def _families():
    import itertools
    parent = list(range(len(vtables)))
    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]; x = parent[x]
        return x
    by = collections.defaultdict(list)
    for k, vt in enumerate(vtables):
        for n in range(1, vt['n']):
            f = struct.unpack_from('<I', ram, vt['addr'] + 8 * n + 4)[0]
            if f:
                by[(n, f)].append(k)
    pair = collections.Counter()
    for (n, f), ks in by.items():
        if 2 <= len(ks) <= 12:   # (functions shared by many vtables: library stubs, pure virtuals)
            for a in ks:
                for b in ks:
                    if a < b:
                        pair[(a, b)] += 1
    for (a, b), c in pair.items():
        if c >= 3:
            ra, rb = find(a), find(b)
            if ra != rb:
                parent[ra] = rb
    return [find(k) for k in range(len(vtables))]
family = _families()
by_class = collections.defaultdict(set)
for k, vt in enumerate(vtables):
    by_class[vt['class']].add(family[k])

# where each class keeps its vtable pointer: constructors store the vtable's address at this+off
def _vptr_offsets():
    w = lambda a: struct.unpack_from('<I', ram, a)[0]
    starts = {vt['addr']: k for k, vt in enumerate(vtables)}
    reg, stores = {}, collections.defaultdict(set)
    for a in range(0x100000, 0x617A14, 4):
        ins = w(a); op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31; imm = ins & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 0x0F: reg[rt] = imm << 16; continue
        if op == 0x09 and rs in reg: reg[rt] = (reg[rs] + simm) & 0xFFFFFFFF; continue
        if op == 0x0D and rs in reg: reg[rt] = reg[rs] | imm; continue
        if op == 0x2B and rt in reg and reg[rt] in starts: stores[starts[reg[rt]]].add(simm); continue
        if op in (0, 0x1C): reg.pop(ins >> 11 & 31, None)
        elif op not in (0x2B, 0x29, 0x28, 0x3F, 0x39, 0x04, 0x05, 0x01, 0x02, 0x03, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17): reg.pop(rt, None)
        if op in (2, 3) or (op == 0 and (ins & 0x3F) in (8, 9)): reg = {}
    return stores
vptr_off = _vptr_offsets()
fstarts = sorted(funcs)
def _regs_written(ins):
    """argument registers (4-11 ints, 44-47 = f12-f15) an instruction writes"""
    op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31; rd = ins >> 11 & 31
    out = set()
    if op in (0, 0x1C) and rd: out.add(rd)
    elif op == 0x11:
        if rs == 4: out.add(32 + (ins >> 11 & 31))          # mtc1 -> fs
        elif rs in (0x10, 0x14): out.add(32 + (ins >> 6 & 31))  # fd
    elif op == 0x31: out.add(32 + rt)                        # lwc1
    elif op not in (0x2B, 0x29, 0x28, 0x3F, 0x39, 0x04, 0x05, 0x01, 0x14, 0x15, 0x16, 0x17, 0x02, 0x03, 0x1F):
        if rt: out.add(rt)
    return out
FREAD_CACHE = {}
def callee_reads(addr):
    """int (a0-t3) and float (f12-f15) argument registers a function reads before writing them:
    a straight walk to its first return (branches taken both ways is beyond this; good enough)"""
    if addr in FREAD_CACHE:
        return FREAD_CACHE[addr]
    w = lambda x: struct.unpack_from('<I', ram, x)[0]
    def srcs_of(ins):
        op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31
        srcs = set()
        if op == 0x11:
            if rs == 4: srcs.add(rt)               # mtc1 reads rt
            elif rs in (0x10, 0x14):
                srcs |= {32 + (ins >> 11 & 31), 32 + (ins >> 16 & 31)}
        elif op == 0x39: srcs |= {32 + rt, rs}     # swc1
        elif op == 0x31: srcs.add(rs)
        elif op in (0, 0x1C): srcs |= {rs, rt}
        elif op in (0x2B, 0x29, 0x28, 0x3F, 0x04, 0x05, 0x14, 0x15): srcs |= {rs, rt}
        elif op in (2, 3): pass
        else: srcs.add(rs)
        return srcs
    def wr_of(ins):
        op = ins >> 26
        return _regs_written(ins) if op != 0x11 or (ins >> 21 & 31) != 0 else {ins >> 16 & 31}
    written, read = set(), set()
    def note(ins):
        for r in srcs_of(ins):
            if (4 <= r <= 11 or 44 <= r <= 47) and r not in written:
                read.add(r)
    x = addr
    while x < addr + 4 * 400:
        ins = w(x); op = ins >> 26; rs = ins >> 21 & 31; fn = ins & 0x3F
        note(ins)
        if op in (2, 3) or (op == 0 and fn in (8, 9)):
            dl = w(x + 4)          # the delay slot runs before the jump
            note(dl); written |= wr_of(dl)
            if op == 3 or (op == 0 and fn == 9):
                written |= set(range(4, 12)) | set(range(44, 48))
                x += 8; continue
            break                  # jr / j: return or tail call
        written |= wr_of(ins)
        x += 4
    FREAD_CACHE[addr] = read
    return read

def mips_calls(name):
    """for each vtable call in the caller's MIPS: (vptr offset, slot) -> argument registers set
    since the last call (all of them when none came before: the caller's own may pass through).
    A forward walk; register state is carried to branch targets (delay slots included, likely
    branches only on the taken side) and merged there."""
    a = syms.get(name) or (int(name[5:], 16) if re.fullmatch(r'func_[0-9A-F]{8}', name) else None)
    if not a:
        return None
    import bisect
    k = bisect.bisect_right(fstarts, a)
    end = min(fstarts[k] if k < len(fstarts) else a + 0x4000, a + 0x10000)
    w = lambda x: struct.unpack_from('<I', ram, x)[0]
    out = collections.defaultdict(set)

    def step(st, ins):
        vt, ent, fnreg, since = st
        op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31
        simm = (ins & 0xFFFF) - 0x10000 if ins & 0x8000 else ins & 0xFFFF
        since |= _regs_written(ins)
        if op == 0x23:   # lw
            if rs in vt:
                fnreg[rt] = (vt[rs], simm - 4)
            elif rs in ent:
                fnreg[rt] = (ent[rs][0], ent[rs][1] + simm - 4)
            else:
                fnreg.pop(rt, None)
            ent.pop(rt, None)
            vt[rt] = simm
            return
        if op == 0x09 and (rs in vt or rs in ent):   # addiu on a vtable pointer
            e = (vt[rs], simm) if rs in vt else (ent[rs][0], ent[rs][1] + simm)
            vt.pop(rt, None); fnreg.pop(rt, None); ent[rt] = e
            return
        for r in _regs_written(ins):
            vt.pop(r, None); ent.pop(r, None); fnreg.pop(r, None)

    def copy(st):
        return (dict(st[0]), dict(st[1]), dict(st[2]), set(st[3]))
    def merge(x, y):
        if x is None: return copy(y)
        if y is None: return x
        res = []
        for d1, d2 in zip(x[:3], y[:3]):
            d = dict(d2); d.update(d1)   # keep whatever either path knows
            res.append(d)
        return (res[0], res[1], res[2], x[3] | y[3])

    pend = {}
    st = ({}, {}, {}, set(range(4, 12)) | set(range(44, 48)) | {99})   # 99: before any call the caller may pass its own through
    x = a
    while x < end:
        if x in pend:
            st = merge(st, pend.pop(x))
        if st is None:
            x += 4; continue
        ins = w(x); op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31; fn = ins & 0x3F
        simm = (ins & 0xFFFF) - 0x10000 if ins & 0x8000 else ins & 0xFFFF
        dl = w(x + 4)
        if op == 0 and fn == 9:          # jalr
            got = st[3] | _regs_written(dl)
            if rs in st[2]:
                out[st[2][rs]] |= got
            step(st, dl)
            st = (st[0], st[1], st[2], set())
            for r in list(range(1, 16)) + [24, 25]:
                st[0].pop(r, None); st[1].pop(r, None); st[2].pop(r, None)
            x += 8; continue
        if op == 3:                       # jal
            step(st, dl)
            st = (st[0], st[1], st[2], set())
            for r in list(range(1, 16)) + [24, 25]:
                st[0].pop(r, None); st[1].pop(r, None); st[2].pop(r, None)
            x += 8; continue
        if op == 0 and fn == 8 or op == 2:   # jr / j
            st = None; x += 8; continue
        regimm_br = op == 1 and rt in (0, 1, 2, 3)
        if op in (4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17) or regimm_br:
            tgt = x + 4 + (simm << 2)
            likely = op >= 0x14 or (regimm_br and rt in (2, 3))
            taken = copy(st); step(taken, dl)
            if tgt > x and tgt < end:
                pend[tgt] = merge(pend.get(tgt), taken)
            uncond = op == 4 and rs == 0 and rt == 0
            if uncond:
                st = None
            elif not likely:
                step(st, dl)
            x += 8; continue
        step(st, ins)
        x += 4
    return out

def mips_slots(name):
    """(vptr offset, slot) pairs the caller's MIPS loads a vtable entry through"""
    a = syms.get(name) or (int(name[5:], 16) if re.fullmatch(r'func_[0-9A-F]{8}', name) else None)
    if not a:
        return None
    import bisect
    k = bisect.bisect_right(fstarts, a)
    end = fstarts[k] if k < len(fstarts) else a + 0x4000
    w = lambda x: struct.unpack_from('<I', ram, x)[0]
    vt, ent, pairs = {}, {}, set()
    for x in range(a, min(end, a + 0x10000), 4):
        ins = w(x); op = ins >> 26; rs = ins >> 21 & 31; rt = ins >> 16 & 31; imm = ins & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 0x23:  # lw
            if rs in vt:
                pairs.add((vt[rs], simm - 4 if simm % 8 == 4 else simm - (simm % 8)))
            elif rs in ent:
                pairs.add((ent[rs][0], ent[rs][1] + simm - (simm % 8)))
            vt.pop(rt, None); ent.pop(rt, None)
            vt[rt] = simm
            continue
        if op == 0x09 and rs in vt:
            ent[rt] = (vt[rs], simm); vt.pop(rt, None); continue
        if op in (0, 0x1C):
            rd = ins >> 11 & 31
            if op == 0 and (ins & 0x3F) in (0x21, 0x2D) and (rt == 0) and rs in vt: vt[rd] = vt[rs]; continue
            if op == 0 and (ins & 0x3F) in (0x21, 0x2D) and (rt == 0) and rs in ent: ent[rd] = ent[rs]; continue
            vt.pop(rd, None); ent.pop(rd, None)
        elif op not in (0x2B, 0x29, 0x28, 0x3F, 0x39, 0x04, 0x05, 0x01, 0x14, 0x15, 0x16, 0x17, 0x02, 0x03):
            vt.pop(rt, None); ent.pop(rt, None)
    return pairs

def slot_fn(vt, off):
    if off % 8 or off // 8 >= vt['n']:
        return None
    d, i, f = struct.unpack_from('<hhI', ram, vt['addr'] + off)
    return f or None

# ---- native definitions ----
def strip_comments(t):
    return re.sub(r'//[^\n]*|/\*.*?\*/', '', t, flags=re.S)

def split_params(p):
    out, depth, cur = [], 0, ''
    for ch in p:
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip()); cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    if out == ['void']:
        return []
    return out

TYPEDEF_SIZES = {}
def kind(t):
    """an argument's stack class: f (4-byte float), d (8-byte double), q (8-byte int), i (4 bytes), ... (variadic)"""
    t = re.sub(r'\b(const|volatile|struct|union|enum|unsigned|signed|register)\b', ' ', t).strip()
    if t.startswith('...'):
        return '...'
    if '*' in t or '[' in t or '(' in t:
        return 'i'
    w = t.split()
    base = w[0] if w else ''
    if base in ('f32', 'float'):
        return 'f'
    if base in ('f64', 'double'):
        return 'd'
    if base in ('s64', 'u64', 'long') and (base != 'long' or w[1:2] == ['long']):
        return 'q'
    if base in ('long',) and 'long' in w[1:]:
        return 'q'
    if base in ('__int64', 'int64_t', 'uint64_t', 'u128', 's128'):
        return 'q' if '128' not in base else 'x'
    return 'i'

def param_kind(p):
    p = p.strip()
    if p == '...':
        return '...'
    # function pointer parameter
    if re.search(r'\(\s*\*', p):
        return 'i'
    # drop the name
    m = re.match(r'(.*?)(\b[A-Za-z_]\w*)\s*(\[[^\]]*\])?$', p)
    t = p
    if m and m.group(1).strip() and not re.fullmatch(r'(const\s+)?(unsigned|signed)?\s*(int|char|short|long)?', p):
        t = m.group(1) + (m.group(3) or '')
    return kind(t)

defs = {}  # name -> (where, ret kind, [kinds], text)
RECOMP_REGS = {}
USED = {}  # name -> [does the body read parameter i]
DEF_RE = re.compile(r'^[ \t]*(?:extern[ \t]+"C"[ \t]+)?(?:static[ \t]+)?(?:inline[ \t]+)?([A-Za-z_][\w \t\*]*?)[ \t\*]*\b(func_[0-9A-F]{8}|\w+__\w+)[ \t]*\(([^;{}]*?)\)\s*(?:throw\s*\(\s*\)\s*)?(?:const\s*)?\{', re.M)
def pname(p):
    p = p.strip()
    m = re.search(r'\(\s*\*+\s*(\w+)\s*\)', p)
    if m:
        return m.group(1)
    m = re.search(r'(\w+)\s*(\[[^\]]*\])?\s*$', p)
    return m.group(1) if m else None
def body_at(t, i):
    depth, j = 0, i
    while j < len(t):
        if t[j] == '{': depth += 1
        elif t[j] == '}':
            depth -= 1
            if depth == 0: return t[i:j]
        j += 1
    return t[i:]
def add_defs(path, where):
    t = strip_comments(path.read_text(errors='replace'))
    for m in DEF_RE.finditer(t):
        ret, name, params = m.group(1), m.group(2), m.group(3)
        if name in defs and (defs[name][0] == 'override' or where == 'decomp'):
            continue
        body = body_at(t, m.end() - 1)
        ps = split_params(params)
        used = []
        for p in ps:
            n = pname(p)
            used.append(n is None or n in ('void',) or re.search(r'' + re.escape(n) + r'', body) is not None)
        USED[name] = used
        if name in defs and defs[name][0] == 'override':
            continue
        if where == 'decomp' and name in defs:
            continue
        r = ret.strip().split()
        rk = 'v' if r and r[-1] == 'void' and '*' not in ret else kind(ret)
        defs[name] = (where, rk, [param_kind(p) for p in split_params(params)], str(path.relative_to(ROOT)) + ': ' + name + '(' + ' '.join(params.split()) + ')')
for p in OVR.rglob('*.c*'):
    add_defs(p, 'override')
for p in DEC.rglob('*.c*'):
    add_defs(p, 'decomp')
for p in RUN.glob('recomp_gen*.c'):
    t = p.read_text(errors='replace')
    for m in re.finditer(r'\n(\w+) gr_\w+\(([^)]*)\) __asm__\("_(\w+)"\);', t):
        name = m.group(3)
        if name not in defs:
            ps = split_params(m.group(2))
            regs = [x.split()[-1] for x in ps]
            defs[name] = ('recomp', 'i' if m.group(1) != 'float' else 'f', ['f' if r.startswith('f') else 'i' for r in regs], str(p.relative_to(ROOT)) + ': ' + name + '(' + m.group(2) + ')')
            RECOMP_REGS[name] = regs

def sig_of(addr):
    n = native_name.get(addr)
    return n, defs.get(n)

# ---- call sites ----
CALL_TYPE = re.compile(r'typedef\s+([^;()]*?)\(\s*\*\s*(\w+)\s*\)\s*\(([^;]*?)\)\s*;')
STRUCT_FN = re.compile(r'\b([A-Za-z_][\w\s\*]*?)\(\s*\*\s*(\w+)\s*\)\s*\(([^;]*?)\)\s*;')

def find_args(t, i):
    """t[i] == '(' : the argument text up to the matching ')'"""
    depth, j = 0, i
    while j < len(t):
        if t[j] == '(':
            depth += 1
        elif t[j] == ')':
            depth -= 1
            if depth == 0:
                return t[i + 1:j], j
        j += 1
    return None, i

def arg_count(a):
    return len(split_params(a)) if a.strip() else 0

HEX = r'(0x[0-9A-Fa-f]+|\d+)'
def slot_from(expr):
    """the vtable slot offset an entry expression reads, or None"""
    m = re.search(r'(?:->|\.)\s*(?:vtbl|vtable|vt|vptr)\s*\+\s*' + HEX + r'\s*$', expr.strip().rstrip(';'))
    if m and '(char' not in expr:      # typed entry pointer: o->vtbl + 7 is slot 7
        return int(m.group(1), 0) * 8
    m = re.search(r'(?:->|\.)\s*(?:vtbl|vtable|vt|vptr)\s*\[\s*' + HEX + r'\s*\]', expr)
    if m:                               # &self->vt[N]
        return int(m.group(1), 0) * 8
    for pat in (r'\b(?:method|entry|ventry|vfn|vmethod|virt|vt|slot)\s*\(\s*[^,]+,\s*' + HEX + r'\s*\)',
                r'vtbl\s*\[\s*(\d+)\s*\]', r'vtable\s*\[\s*(\d+)\s*\]',
                r'\+\s*' + HEX + r'\s*\)?\s*$', r'\+\s*' + HEX + r'\s*\)', r'\+\s*' + HEX):
        ms = list(re.finditer(pat, expr))
        if ms:
            v = ms[-1].group(1)
            v = int(v, 0)
            if 'vtbl' in pat or 'vtable' in pat:
                v *= 8
            return v
    return None

sites = []
def scan(path, where):
    raw = path.read_text(errors='replace')
    t = strip_comments(raw)
    types = {m.group(2): (m.group(1), m.group(3)) for m in CALL_TYPE.finditer(t)}
    fields = {}
    for m in STRUCT_FN.finditer(t):
        fields.setdefault(m.group(2), (m.group(1), m.group(3)))
    lines = t[:0]
    def lineno(i):
        return t.count('\n', 0, i) + 1
    dpos = [(m.start(), m.group(2)) for m in DEF_RE.finditer(t)]
    import bisect
    def caller_at(i):
        k = bisect.bisect_right(dpos, (i, '~')) - 1
        return dpos[k][1] if k >= 0 else '?'
    found = []
    # ((T)expr)(args)  /  ((R (*)(P))expr)(args)  /  M2C_FIELD(x, R (**)(P), 4)(args)
    for m in re.finditer(r'\(\s*\(\s*(\w+)\s*\)', t):
        if m.group(1) in types:
            # find the end of the cast expression: matching paren of the outer '('
            inner, j = find_args(t, m.start())
            if inner is None:
                continue
            k = j + 1
            while k < len(t) and t[k] in ' \t\n':
                k += 1
            if k < len(t) and t[k] == '(':
                args, e = find_args(t, k)
                r, p = types[m.group(1)]
                found.append((m.start(), r, p, inner, args))
    for m in re.finditer(r'\(\s*\(\s*([^()]*?)\(\s*\*+\s*\)\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)\s*\)', t):
        inner, j = find_args(t, m.start())
        if inner is None:
            continue
        k = j + 1
        while k < len(t) and t[k] in ' \t\n':
            k += 1
        if k < len(t) and t[k] == '(':
            args, e = find_args(t, k)
            found.append((m.start(), m.group(1), m.group(2), inner, args))
    for m in re.finditer(r'M2C_FIELD\s*\(', t):
        inner, j = find_args(t, m.end() - 1)
        if inner is None:
            continue
        mm = re.search(r',\s*([^,]*?)\(\s*\*\*\s*\)\s*\((.*)\)\s*,\s*' + HEX + r'\s*$', inner, re.S)
        if not mm:
            continue
        k = j + 1
        while k < len(t) and t[k] in ' \t\n':
            k += 1
        if k < len(t) and t[k] == '(':
            args, e = find_args(t, k)
            found.append((m.start(), mm.group(1), mm.group(2), inner, args))
    for m in re.finditer(r'(\w+)\s*->\s*(\w+)\s*\(', t):
        if m.group(2) in fields and m.group(2) not in types:
            args, e = find_args(t, m.end() - 1)
            if args is None:
                continue
            r, p = fields[m.group(2)]
            found.append((m.start(), r, p, m.group(1), args))
    sites_caller = caller_at
    for pos, r, p, expr, args in found:
        # the entry variable's definition, for its slot
        ctx = expr
        vm = re.match(r'\s*(\w+)\s*->\s*\w+\s*$', expr) or re.match(r'^\s*(\w+)\s*$', expr) or re.search(r'\b(\w+)\s*->\s*fn\b', expr)
        if vm:
            var = vm.group(1)
            back = t[max(0, pos - 1500):pos]
            dm = list(re.finditer(r'\b' + re.escape(var) + r'\s*=\s*([^;]+);', back))
            if dm:
                ctx = dm[-1].group(1)
        slot = slot_from(ctx)
        ctxcls = set()
        cm = re.match(r'(\w+?)__', sites_caller(pos))
        if cm and cm.group(1) in by_class: ctxcls.add(cm.group(1))
        for part in ([] if ctxcls else path.parts[-2:-1]):
            for c in part.split('_'):
                if c in by_class: ctxcls.add(c)
        here = caller_at(pos)
        callers = [here] if here != '?' else sorted({n for _, n in dpos if re.fullmatch(r'func_[0-9A-F]{8}', n) or n in syms})
        sites.append({'callers': callers, 'classes': sorted(ctxcls), 'file': str(path.relative_to(ROOT)), 'line': lineno(pos), 'caller': caller_at(pos), 'where': where,
                      'ret': 'v' if r.strip() == 'void' else kind(r), 'params': [param_kind(x) for x in split_params(p)],
                      'nargs': arg_count(args), 'slot': slot, 'expr': ' '.join(ctx.split())[:160],
                      'call': ' '.join(t[pos:pos + 200].split())[:200]})

def scan_all():
  ovr_names = set()
  for p in OVR.rglob('*.c*'):
    ovr_names.add(p.relative_to(OVR).as_posix())
  for p in OVR.rglob('*.c*'):
    scan(p, 'override')
  for p in DEC.rglob('*.c*'):
    if p.relative_to(DEC).as_posix() in ovr_names:
        continue
    scan(p, 'decomp')

sys.path.insert(0, str(ROOT / 'tools'))
_cp = None
def recomp_used(name, addr):
    global _cp
    if _cp is None:
        import check_passthrough as _m
        _cp = _m
    mask = _cp.reads(addr)
    out = []
    for r in RECOMP_REGS[name]:
        if r.startswith('f'):
            out.append(True)
        else:
            rr = r.replace('_in', '')
            n = {'a0': 4, 'a1': 5, 'a2': 6, 'a3': 7, 't0': 8, 't1': 9, 't2': 10, 't3': 11}.get(rr)
            out.append(n is None or bool(mask >> n & 1))
    return out

def cls(k):
    return 'f' if k == 'f' else 'd' if k == 'd' else 'q' if k == 'q' else 'i'

def mismatch(cast_ret, cast_params, nargs, callee, name=None, addr=None):
    where, rk, ks, text = callee
    probs = []
    if '...' in ks or '...' in cast_params:
        return probs
    a = cast_params if cast_params else ['i'] * nargs
    used = recomp_used(name, addr) if where == 'recomp' else USED.get(name, [True] * len(ks))
    for n, k in enumerate(ks):
        if n < len(used) and not used[n]:
            continue
        if n >= len(a):
            probs.append('arg %d (%s) read, not passed' % (n, k))
            break
        if cls(a[n]) != cls(k):
            probs.append('arg %d: %s passed, read as %s' % (n, a[n], k))
            break
    if where != 'recomp':
        if (cast_ret in 'fd') != (rk in 'fd') and cast_ret != 'v' and rk != 'v':
            probs.append('return %s read, callee returns %s' % (cast_ret, rk))
        if cast_ret in 'fd' and rk == 'v':
            probs.append('float return read from a void callee')
    elif cast_ret in 'fd':
        probs.append('float return read from a recompiled callee (int return)')
    return probs

def REGN(r):
    return ('a%d' % (r - 4) if r < 8 else 't%d' % (r - 8)) if r < 12 else 'f%d' % (r - 32)

def mips_disagree(s):
    """callee-independent check: the C call's int and float argument counts against the argument
    registers the original MIPS sets for the same vtable call (99 = before the caller's first call,
    when its own arguments may pass straight through, so missing ones can't be told)"""
    if not s.get('mips_found'):
        return []
    regs = set(s['mips_set'])
    ni = sum(1 for k in s['params'] if k not in ('f', 'd'))
    nf = sum(1 for k in s['params'] if k == 'f')
    ci = 0
    while 4 + ci in regs and ci < 8:
        ci += 1
    cf = 0
    while 44 + cf in regs and cf < 8:
        cf += 1
    p = []
    if ni > ci:
        p.append('C passes %d ints, MIPS sets %d' % (ni, ci))
    if nf > cf:
        p.append('C passes %d floats, MIPS sets %d' % (nf, cf))
    if cf > nf and 99 not in regs:
        p.append('MIPS sets %d floats, C passes %d' % (cf, nf))
    return p

def main():
    argv = sys.argv[1:]
    if '--sig' in argv:
        n = argv[argv.index('--sig') + 1]
        print(defs.get(n))
        return
    if '--slot' in argv:
        off = int(argv[argv.index('--slot') + 1], 0)
        cl = argv[argv.index('--class') + 1] if '--class' in argv else None
        for vt in vtables:
            if cl and vt['class'] != cl:
                continue
            f = slot_fn(vt, off)
            if f:
                n, d = sig_of(f)
                print('%08X %-40s delta %6d  %08X %s' % (vt['addr'], vt['class'], vt['delta'], f, d[3] if d else n))
        return
    scan_all()
    out = []
    unresolved = 0
    for s in sites:
        if s['slot'] is None:
            unresolved += 1
            s['candidates'] = None
            if '--all' in argv:
                out.append(s)
            continue
        bad, good = collections.defaultdict(list), 0
        fams = set()
        for c in s['classes']:
            fams |= by_class.get(c, set())
        s['scoped'] = bool(fams)
        voffs, setregs, mc = set(), set(), None
        for cn in s['callers']:
            m1 = mips_calls(cn)
            if not m1:
                continue
            for (v, sl), rr in m1.items():
                if sl == s['slot']:
                    voffs.add(v); setregs |= rr; mc = True
        s['vptr'] = sorted(voffs)
        s['mips_set'] = sorted(setregs)
        s['mips_found'] = bool(mc)
        for k, vt in enumerate(vtables):
            if fams and family[k] not in fams:
                continue
            if voffs and vptr_off.get(k) and not (vptr_off[k] & voffs):
                continue
            f = slot_fn(vt, s['slot'])
            if not f:
                continue
            if setregs and not (callee_reads(f) - {4} <= setregs):
                continue   # (it reads a register this call never sets: not what the game calls here)
            n, d = sig_of(f)
            if not d:
                continue
            p = mismatch(s['ret'], s['params'], s['nargs'], d, n, f)
            if p:
                bad[(f, n, d[3], tuple(p))].append(vt['class'] + ('' if vt['delta'] == 0 else '@%d' % vt['delta']))
            else:
                good += 1
        s['ok_candidates'] = good
        s['candidates'] = [{'fn': '%08X' % k[0], 'name': k[1], 'def': k[2], 'problems': list(k[3]), 'vtables': v} for k, v in bad.items()]
        if s['candidates'] or '--all' in argv:
            out.append(s)
    print('families %d; sites with a class %d, flagged among them %d' % (len(set(family)), sum(1 for s in sites if s.get('scoped')), sum(1 for s in out if s.get('candidates') and s.get('scoped'))), file=sys.stderr)
    print('vtables %d, native defs %d, call sites %d (slot unknown %d), flagged %d' % (len(vtables), len(defs), len(sites), unresolved, sum(1 for s in out if s.get('candidates'))), file=sys.stderr)
    if '--mips' in argv:
        n = 0
        for s in sites:
            p = mips_disagree(s)
            if p:
                n += 1
                print('%s:%d %s  slot %s  C %s  MIPS %s: %s' % (s['file'], s['line'], ','.join(s['callers'][:2]), hex(s['slot']),
                      ''.join(s['params']), ' '.join(REGN(r) for r in s['mips_set'] if 4 <= r <= 11 or 44 <= r <= 51), '; '.join(p)))
        print('sites checked against the MIPS %d, disagreeing %d' % (sum(1 for s in sites if s.get('mips_found')), n), file=sys.stderr)
        return
    if '--json' in argv:
        json.dump(out, open(argv[argv.index('--json') + 1], 'w'), indent=1)
    else:
        for s in out:
            if not s.get('candidates'):
                continue
            print('%s:%d %s  slot %s  call %s' % (s['file'], s['line'], s['caller'], hex(s['slot']), s['call'][:120]))
            for c in s['candidates'][:6]:
                print('    %s %s: %s  [%s%s]' % (c['fn'], c['name'], '; '.join(c['problems']), ', '.join(c['vtables'][:4]), ' +%d' % (len(c['vtables']) - 4) if len(c['vtables']) > 4 else ''))

main()
