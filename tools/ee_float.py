"""The EE FPU's single-precision operations on raw bits, in Python: the same model as
src/game/runtime/ee_float.c (add/sub/div) and game_native.c (the Booth-tree multiply).
tools/port_build.py folds constant float expressions of the EE-exact sources with it, the way the
PS2's compiler folded them (180.0f * (1.0f / 3.6f) is 0x4247FFFF there, not 50.0f).
Self-test against the C: py -3 -I tools/ee_float.py test EXE   (EXE: scratch build of ee_float.c)"""
M32 = 0xFFFFFFFF


def _exp(x): return (x >> 23) & 0xFF
def _mant(x): return (x & 0x7FFFFF) | 0x800000


def _s32(v):
    v &= M32
    return v - (1 << 32) if v >> 31 else v


def _clz(v):
    return 32 - v.bit_length()


def _doadd(a, b):
    ea, eb = _exp(a), _exp(b)
    if ea < eb:
        a, b, ea, eb = b, a, eb, ea
    r = ea - eb
    if r >= 25:
        return a
    ma, mb = _mant(a), _mant(b)
    if a >> 31: ma = -ma
    if b >> 31: mb = -mb
    man = _s32(_s32(ma << 6) + (_s32(mb << 6) >> r))
    if man == 0:
        return 0
    sign = 0x80000000 if man < 0 else 0
    am = (-man if man < 0 else man) & M32
    e = ea - 6
    lz = _clz(am)
    amount = 0 if lz <= 8 else 8 if lz <= 16 else 16 if lz <= 24 else 24
    e -= amount
    am = (am << amount) & M32
    msb = 31 - _clz(am >> 23)
    e += msb
    am >>= msb
    if e > 255: return sign | 0x7FFFFFFF
    if e < 1: return sign
    return sign | (e << 23) | (am & 0x7FFFFF)


def add(a, b):
    ea, eb = _exp(a), _exp(b)
    if not ea or not eb:
        if ea: return a
        if eb: return b
        return a & b & 0x80000000
    d = ea - eb
    if 1 <= d <= 24:
        b &= (M32 << (d - 1)) & M32
    elif -24 <= d <= -1:
        a &= (M32 << (-d - 1)) & M32
    return _doadd(a, b)


def sub(a, b):
    return add(a, b ^ 0x80000000)


def _booth(a, b, k):
    t = ((b << 1) if k == 0 else (b >> (2 * k - 1))) & 7
    p = (a << (2 * k)) & M32
    neg = 0
    if t == 3 or t == 4: p = (p + p) & M32
    if 4 <= t <= 6:
        p ^= (M32 << (2 * k)) & M32
        neg = 1 << (2 * k)
    return (0 if t in (0, 7) else p), neg


def _add3(x, y, z):
    u = x ^ y
    return u ^ z, (((u & z) | (x & y)) << 1) & M32


def _mul_mant(a, b):
    full = a * b
    if full & 0x7F8000:
        return full
    d, n = [], []
    for k in range(8):
        p, g = _booth(a, b, k); d.append(p); n.append(g)
    l0, h0 = _add3(d[1], d[2], d[3])
    l1, h1 = _add3(d[4] & ~0x7FF & M32, d[5] & ~0xFFF & M32, d[6])
    h1 |= n[6] | (d[5] & 0x800)
    d[7] = (d[7] | ((d[5] & 0x400) + n[5])) & M32
    l2, h2 = _add3(d[0], l0, h0)
    l3, h3 = _add3(d[7], l1, h1)
    l4, h4 = _add3(h2, l3, h3)
    l5, h5 = _add3(l2, l4, h4)
    h5 = (h5 + n[7]) & M32
    sm = ((l5 & 0xFFFF8000) + (h5 & 0xFFFF8000)) & M32
    return full - ((sm ^ full) & 0x8000)


def mul(x, y):
    ex, ey = _exp(x), _exp(y)
    sign = (x ^ y) & 0x80000000
    if not ex or not ey: return sign
    e = ex + ey - 127
    m = _mul_mant(_mant(x), _mant(y)) >> 23
    if m > 0xFFFFFF: m >>= 1; e += 1
    if e > 255: return sign | 0x7FFFFFFF
    if e < 1: return sign
    return sign | (e << 23) | (m & 0x7FFFFF)


def _sel(sm, cr):
    t = _s32(((sm & ~0xFFFFFF) + cr) | (sm & 0xFFFFFF))
    return 1 if t >= (1 << 23) else (-1 if t < -(1 << 24) else 0)


def div(x, y):
    ea, eb = _exp(x), _exp(y)
    sign = (x ^ y) & 0x80000000
    if not ea: return sign if eb else sign | 0x7FFFFFFF
    if not eb: return sign | 0x7FFFFFFF
    bm = (_mant(y) << 2) & M32
    cs = (_mant(x) << 2) & M32; cc = 0; q = 0; qb = 1
    for _ in range(25):
        q = ((q << 1) + qb) & M32
        ad = (~bm & M32) if qb > 0 else (bm if qb < 0 else 0)
        if qb > 0: cc = (cc + 1) & M32
        u = cs ^ cc; lo = u ^ ad; hi = (((cs & cc) | (u & ad)) << 1) & M32
        qb = _sel(lo, hi) if qb else _sel(cs, cc)
        cs = (lo << 1) & M32; cc = (hi << 1) & M32
    e = ea - eb + 126
    if q >= (1 << 24): e += 1; q >>= 1
    if e > 255: return sign | 0x7FFFFFFF
    if e < 1: return sign
    return sign | (e << 23) | (q & 0x7FFFFF)


def cvtsw(v):
    """int to float: exact below 2^24, truncated above"""
    v = _s32(v)
    if not v: return 0
    sign = 0x80000000 if v < 0 else 0
    m = -v if v < 0 else v
    top = m.bit_length() - 1
    m = m >> (top - 23) if top > 23 else m << (23 - top)
    return sign | ((127 + top) << 23) | (m & 0x7FFFFF)


OPS = {"fadd": add, "fsub": sub, "fmul": mul, "fdiv": div}

if __name__ == "__main__":
    import random, subprocess, sys
    if sys.argv[1:2] == ["test"]:
        rnd = random.Random(1)
        cases = []
        for _ in range(20000):
            a = rnd.getrandbits(32); b = rnd.getrandbits(32)
            if rnd.random() < 0.5:
                b = (b & 0x807FFFFF) | (((a >> 23) & 0xFF) + rnd.randint(-30, 30)) % 256 << 23
            cases.append((a, b))
        inp = "".join(f"{a:08X} {b:08X}\n" for a, b in cases)
        out = subprocess.run([sys.argv[2]], input=inp, capture_output=True, text=True).stdout.split()
        bad = 0
        for (a, b), k in zip(cases, range(0, len(out), 4)):
            want = [int(x, 16) for x in out[k:k + 4]]
            got = [add(a, b), sub(a, b), mul(a, b), div(a, b)]
            if want != got:
                bad += 1
                if bad < 5: print(f"{a:08X} {b:08X} want {want} got {got}")
        print(len(cases), "cases,", bad, "mismatches")


# ---- the PS2 compiler's constant arithmetic (ee-gcc 2.96): exact, then truncated toward zero ----
# (MIPS: 1.0f / 3.6f is 0x3E8E38E3 and the literal 6.2831853f is 0x40C90FDA; IEEE rounding gives
# ...E4 and ...DB)
from fractions import Fraction as _F
import re as _re
import struct as _st


def _value(bits):
    e, m = _exp(bits), bits & 0x7FFFFF
    if not e:
        return _F(0)
    v = _F(m | 0x800000, 1 << 23) * (_F(2) ** (e - 127))
    return -v if bits >> 31 else v


def trunc_bits(v):
    """the float nearest v toward zero (no infinity: the EE's largest is 0x7FFFFFFF)"""
    v = _F(v)
    if v == 0:
        return 0
    sign = 0x80000000 if v < 0 else 0
    a = -v if v < 0 else v
    e = 127
    while a >= 2: a /= 2; e += 1
    while a < 1: a *= 2; e -= 1
    if e > 255:
        return sign | 0x7FFFFFFF
    if e < 1:
        return sign
    return sign | (e << 23) | (int(a * (1 << 23)) & 0x7FFFFF)


def fold(op, a, b):
    x, y = _value(a), _value(b)
    if op == "fdiv" and y == 0:
        return None
    return trunc_bits({"fadd": x + y, "fsub": x - y, "fmul": x * y, "fdiv": x / y if y else 0}[op])


_TOKENS = _re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\.|[^"\\n])*"|\'(?:\.|[^\'\\n])*\'|'
                      r'(?<![\w.])((?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)([fF])(?![\w.])', _re.S)


def truncate_literals(src):
    """C source with each decimal float literal (1.5f) as the hex float the PS2 compiler made of it"""
    def sub(m):
        if not m.group(1):
            return m.group(0)
        bits = trunc_bits(_F(m.group(1)))
        try:
            if bits == _st.unpack("<I", _st.pack("<f", float(m.group(1))))[0]:
                return m.group(0)
        except OverflowError:  # rounds up to infinity; truncated it is the largest float
            pass
        if _exp(bits) == 255:  # an ordinary number on the EE (0x7FFFFFFF is its largest float)
            pay = bits & 0x3FFFFF
            return f"({'-' if bits >> 31 else ''}__builtin_nan{'' if bits & 0x400000 else 's'}f(\"{pay}\"))"
        f = _st.unpack("<f", _st.pack("<I", bits))[0]
        return f"({f.hex()}f)"
    return _TOKENS.sub(sub, src)


# ---- which float constants a function's MIPS really holds (port_build: binary-checked literals) ----
# The decomp's literals are mostly m2c's shortest round-trip decimals of the binary's constants
# (0x3DCCCCCC prints as 0.099999994f), which truncated would move one ulp; only some are the
# source's own (0.1f, which the PS2 compiler truncated to 0x3DCCCCCC). So a literal is truncated
# only where its function's code holds the truncated value and not the nearest one.
_RAM = None
_STARTS = None


def _ram():
    global _RAM
    if _RAM is None:
        import pathlib
        _RAM = (pathlib.Path(__file__).resolve().parent.parent / "build" / "core" / "ram.bin").read_bytes()
    return _RAM


def _starts():
    """sorted start addresses of every known function (for where one ends)"""
    global _STARTS
    if _STARTS is None:
        import pathlib, bisect
        root = pathlib.Path(__file__).resolve().parent.parent / "third_party" / "gt4-decomp"
        s = set()
        for line in (root / "config" / "symbol_addrs.txt").read_text(errors="replace").splitlines():
            m = _re.match(r"\s*\w+\s*=\s*0x([0-9A-Fa-f]{8});\s*//\s*type:func", line)
            if m:
                s.add(int(m.group(1), 16))
        for p in (root / "src").rglob("*"):
            for m in _re.finditer(r"func_([0-9A-F]{8})", p.name):
                s.add(int(m.group(1), 16))
        _STARTS = sorted(s)
    return _STARTS


def _sext(v):
    return v - 0x10000 if v & 0x8000 else v


def code_float_consts(addr):
    """32-bit values function addr moves into the FPU: lui/ori/addiu then mtc1, or lwc1 from a
    constant address (a linear scan to the next function, no branch tracking)"""
    import bisect
    ram, st = _ram(), _starts()
    i = bisect.bisect_right(st, addr)
    end = min(st[i] if i < len(st) else addr + 0x4000, addr + 0x8000)
    if addr < 0x00100000 or end > len(ram):
        return set()
    reg, out, reach, stop = {}, set(), addr, end
    for a in range(addr, end, 4):
        if a >= stop:
            break
        w = _st.unpack_from("<I", ram, a)[0]
        op, rs, rt, rd, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, w & 0xFFFF
        if op in (1, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17) or (op == 0x11 and rs == 8):  # branches: how far the body reaches
            reach = max(reach, a + 4 + 4 * _sext(imm))
        if w == 0x03E00008 and reach <= a + 4:  # jr ra with nothing after it reached: the end (after the delay slot)
            stop = a + 8
        if op == 0x0F:  # lui
            reg[rt] = imm << 16
        elif op == 0x0D:  # ori
            reg[rt] = (reg[rs] | imm) if reg.get(rs) is not None else None
        elif op == 0x09:  # addiu
            reg[rt] = (reg[rs] + _sext(imm)) & M32 if reg.get(rs) is not None else None
        elif op == 0x11 and rs == 4:  # mtc1
            if reg.get(rt) is not None:
                out.add(reg[rt])
            elif rt == 0:
                out.add(0)
        elif op == 0x31:  # lwc1
            if reg.get(rs) is not None:
                ea = (reg[rs] + _sext(imm)) & M32
                if 0 <= ea < len(ram) - 3:
                    out.add(_st.unpack_from("<I", ram, ea)[0])
        elif op == 0x03 or (op == 0 and (w & 0x3F) == 0x09):  # jal / jalr: the callee may change any temporary
            reg = {k: v for k, v in reg.items() if 16 <= k <= 23}
        elif op in (0, 0x1C):
            reg.pop(rd, None)
        elif 0x08 <= op <= 0x0F or 0x1A <= op <= 0x27 or op == 0x37 or (op in (0x11, 0x12) and rs in (0, 1, 2)):
            reg.pop(rt, None)
        reg.pop(0, None)
    return out


def checked_literals(src, addrs):
    """truncate_literals, but only where the code of the functions at addrs holds the truncated
    value and not the nearest one; returns (text, truncated, kept)"""
    consts = set()
    for a in addrs:
        consts |= {c & 0x7FFFFFFF for c in code_float_consts(a)}  # a literal's minus sign is outside it
    n = [0, 0]

    def sub(m):
        if not m.group(1):
            return m.group(0)
        bits = trunc_bits(_F(m.group(1)))
        try:
            near = _st.unpack("<I", _st.pack("<f", float(m.group(1))))[0]
        except OverflowError:
            near = None
        if bits == near:
            return m.group(0)
        if bits not in consts or near in consts:
            n[1] += 1
            return m.group(0)
        n[0] += 1
        if _exp(bits) == 255:
            pay = bits & 0x3FFFFF
            return f"({'-' if bits >> 31 else ''}__builtin_nan{'' if bits & 0x400000 else 's'}f(\"{pay}\"))"
        f = _st.unpack("<f", _st.pack("<I", bits))[0]
        return f"({f.hex()}f)"
    return _TOKENS.sub(sub, src), n[0], n[1]


_SYMS = None


def source_addrs(name, text):
    """PS2 addresses of the functions a source defines: its file name (func_X / Class__method) and
    any func_X it defines"""
    global _SYMS
    if _SYMS is None:
        import pathlib
        root = pathlib.Path(__file__).resolve().parent.parent / "third_party" / "gt4-decomp"
        _SYMS = {}
        for line in (root / "config" / "symbol_addrs.txt").read_text(errors="replace").splitlines():
            m = _re.match(r"\s*(\w+)\s*=\s*0x([0-9A-Fa-f]{8});\s*//\s*type:func", line)
            if m:
                _SYMS.setdefault(m.group(1), int(m.group(2), 16))
    out = set()
    m = _re.fullmatch(r"func_([0-9A-F]{8})", name)
    if m:
        out.add(int(m.group(1), 16))
    elif name in _SYMS:
        out.add(_SYMS[name])
    for m in _re.finditer(r"\b(func_([0-9A-F]{8})|[A-Za-z]\w*__\w+)\s*\([^;{)]*\)\s*(?:throw\(\)\s*)?\{", text):
        if m.group(2):
            out.add(int(m.group(2), 16))
        elif m.group(1) in _SYMS:
            out.add(_SYMS[m.group(1)])
    return out
