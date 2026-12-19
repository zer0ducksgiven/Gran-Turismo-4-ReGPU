#!/usr/bin/env python3
"""Finds decomp C that drops arguments the original passes through.

gcc 2.96 code often hands its own incoming a1/a2/... straight on to a callee without touching
the register, and the decomp then writes the call (or the function's own signature) with fewer
arguments. On the PS2 the register still held the right value; natively the callee reads
garbage. This tool works it out from the executable:

  1. reads(F): the argument registers (a0-a3, t0-t3) function F reads before writing them, on
     any path, counting those it passes untouched to a callee that reads them (transitively).
  2. passthrough(F, G): at each call from F to G, which of G's read registers still hold F's
     incoming values (F never wrote them before the call).
  3. checks the decomp C: a definition of F with fewer parameters than reads(F) needs, and a call
     from F to G with fewer arguments than the pass-through registers need.

Usage: py -3 tools/check_passthrough.py [--json out.json] [name ...]
Prints one line per finding: file, function, what is missing, and the fix the asm implies."""
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import port_link  # noqa: E402
import port_source  # noqa: E402

ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
CODE_LO, CODE_HI = 0x00100000, 0x00617A14
ARG = list(range(4, 12))  # a0-a3, t0-t3
ARGBITS = sum(1 << r for r in ARG)
NAMES = {4: "a0", 5: "a1", 6: "a2", 7: "a3", 8: "t0", 9: "t1", 10: "t2", 11: "t3"}


def w(a):
    return struct.unpack_from("<I", ram, a)[0]


def s16(x):
    return x - 0x10000 if x & 0x8000 else x


def regs(i):
    """(read set, written set) of one non-control instruction, as register bitmasks."""
    op, rs, rt, rd, fn = i >> 26, (i >> 21) & 31, (i >> 16) & 31, (i >> 11) & 31, i & 63
    R = lambda *r: sum(1 << x for x in r if x)  # noqa: E731
    if i == 0:
        return 0, 0
    if op == 0:
        if fn in (0x00, 0x02, 0x03, 0x38, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F):  # shifts by sa
            return R(rt), R(rd)
        if fn in (0x10, 0x12):  # mfhi / mflo
            return 0, R(rd)
        if fn in (0x11, 0x13):  # mthi / mtlo
            return R(rs), 0
        if fn in (0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F):  # mult/div (hi/lo; EE 3-op mult writes rd)
            return R(rs, rt), R(rd)
        if fn in (0x0C, 0x0D, 0x0F):  # syscall / break / sync
            return 0, 0
        return R(rs, rt), R(rd)
    if op == 0x0F:  # lui
        return 0, R(rt)
    if op in (0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x18, 0x19):  # immediate ALU
        return R(rs), R(rt)
    if op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37, 0x1E, 0x1A, 0x1B, 0x22, 0x26):  # loads
        extra = R(rt) if op in (0x1A, 0x1B, 0x22, 0x26) else 0  # lwl/lwr/ldl/ldr merge into rt
        return R(rs) | extra, R(rt)
    if op in (0x28, 0x29, 0x2B, 0x3F, 0x1F, 0x2A, 0x2E, 0x2C, 0x2D):  # stores
        return R(rs, rt), 0
    if op in (0x31, 0x35, 0x39, 0x3D, 0x36, 0x3E):  # lwc1/ldc1/swc1/sdc1/lqc2/sqc2
        return R(rs), 0
    if op == 0x11:  # COP1
        if rs in (0x04, 0x06):  # mtc1 / ctc1
            return R(rt), 0
        if rs in (0x00, 0x02):  # mfc1 / cfc1
            return 0, R(rt)
        return 0, 0
    if op == 0x12:  # COP2 (VU0 macro): qmfc2 / cfc2 write rt, qmtc2 / ctc2 read it
        if rs in (0x01, 0x02):
            return 0, R(rt)
        if rs in (0x05, 0x06):
            return R(rt), 0
        return 0, 0
    if op == 0x1C:  # MMI: three-register forms
        return R(rs, rt), R(rd)
    if op == 0x2F:  # cache
        return R(rs), 0
    if op == 0x10:  # COP0 (mfc0 writes rt)
        return (0, R(rt)) if rs == 0 else (R(rt), 0)
    return R(rs, rt), 0  # unknown: assume it reads its operands


def control(a):
    """(kind, target) for a control transfer at a, else None. kind: b, bl (likely), j, jal, jr, jalr."""
    i = w(a)
    op, rs, rt = i >> 26, (i >> 21) & 31, (i >> 16) & 31
    if op in (0x04, 0x05, 0x06, 0x07):
        return "b", a + 4 + s16(i & 0xFFFF) * 4, (1 << rs | 1 << rt) & ~1
    if op in (0x14, 0x15, 0x16, 0x17):
        return "bl", a + 4 + s16(i & 0xFFFF) * 4, (1 << rs | 1 << rt) & ~1
    if op == 0x01 and rt in (0x00, 0x01, 0x10, 0x11):
        return ("b", a + 4 + s16(i & 0xFFFF) * 4, (1 << rs) & ~1)
    if op == 0x01 and rt in (0x02, 0x03, 0x12, 0x13):
        return ("bl", a + 4 + s16(i & 0xFFFF) * 4, (1 << rs) & ~1)
    if op == 0x11 and rs == 8:  # bc1f/bc1t (+likely)
        return ("bl" if rt & 2 else "b"), a + 4 + s16(i & 0xFFFF) * 4, 0
    if op in (0x02, 0x03):
        return ("j" if op == 2 else "jal"), ((a + 4) & 0xF0000000) | ((i & 0x03FFFFFF) << 2), 0
    if op == 0 and (i & 63) == 0x08:
        return "jr", rs, (1 << rs) & ~1
    if op == 0 and (i & 63) == 0x09:
        return "jalr", rs, (1 << rs) & ~1
    return None


SYMS = port_link.symbol_addrs()
STARTS = {v[0] for v in SYMS.values() if v[1] == "func" and CODE_LO <= v[0] < CODE_HI}
for a in range(CODE_LO, CODE_HI, 4):
    i = w(a)
    if i >> 26 == 3:
        STARTS.add(((a + 4) & 0xF0000000) | ((i & 0x03FFFFFF) << 2))
# a function only ever reached by a tail `j` is in neither list: the decomp's own files name it
# (func_0036CED0 ends `j func_0036CDF8`, which takes the caller's a1..t0)
for _p in (port_link.UPSTREAM / "src").rglob("*.c*"):
    _stem = port_source.aliases().get(_p.stem, _p.stem)
    if re.fullmatch(r"func_[0-9A-Fa-f]{8}", _stem):
        STARTS.add(int(_stem[5:], 16))
_reads, _busy = {}, set()
# call sites: F -> list of (call address, callee, mask of untouched incoming arg registers)
SITES = {}


def is_varargs(f):
    """A prologue that spills a1..a3 (or more) to the frame: va_start territory, every read is noise."""
    spilled = 0
    for a in range(f, f + 0x40, 4):
        i = w(a)
        if i >> 26 in (0x2B, 0x3F, 0x1F) and (i >> 21) & 31 == 29 and (i >> 16) & 31 in ARG:
            spilled |= 1 << ((i >> 16) & 31)
    return bin(spilled & ARGBITS & ~(1 << 4)).count("1") >= 3


def reads(f):
    """Bitmask of argument registers function f reads before writing (pass-through included)."""
    if f in _reads:
        return _reads[f]
    if f in _busy:  # recursion: what is known so far
        return 0
    _busy.add(f)
    used = 0
    sites = []
    seen = {}
    work = [(f, 0)]  # (address, written mask)
    steps = 0
    while work:
        a, wr = work.pop()
        while True:
            steps += 1
            if steps > 60000 or not (CODE_LO <= a < CODE_HI):
                break
            # already walked here with a subset of these writes: this path can read nothing new
            if a in seen and seen[a] & ~wr == 0:
                break
            seen[a] = seen.get(a, wr) & wr
            c = control(a)
            if c is None:
                r, wm = regs(w(a))
                used |= r & ARGBITS & ~wr
                wr |= wm
                a += 4
                continue
            kind, tgt, rr = c
            used |= rr & ARGBITS & ~wr
            if kind in ("b", "bl"):
                # delay slot runs on the taken path (always for b; only when taken for bl)
                r, wm = regs(w(a + 4))
                taken_wr = wr | wm
                used |= r & ARGBITS & ~wr
                work.append((tgt, taken_wr))
                if kind == "b":
                    wr = taken_wr
                a += 8
                continue
            r, wm = regs(w(a + 4))  # the delay slot of a jump runs first
            used |= r & ARGBITS & ~wr
            wr |= wm
            if kind == "jal":
                g = tgt
                need = reads(g) if g != f else 0
                used |= need & ~wr
                sites.append((a, g, need & ~wr & ARGBITS))
                wr |= ARGBITS  # the callee clobbers the argument registers
                a += 8
                continue
            if kind == "jalr":
                wr |= ARGBITS
                a += 8
                continue
            if kind == "j":
                if tgt in STARTS and tgt != f:  # tail call
                    need = reads(tgt)
                    used |= need & ~wr
                    sites.append((a, tgt, need & ~wr & ARGBITS))
                    break
                a = tgt
                continue
            break  # jr: return or jump table
    _busy.discard(f)
    if is_varargs(f):
        used &= 1 << 4
    _reads[f] = in_order(used & ARGBITS)
    SITES[f] = sites
    return _reads[f]


def in_order(mask):
    """gcc hands out argument registers in order: a read beyond two or more unread registers is
    scratch (hand-written leaf code such as memcmp reads t3 before writing it), not an argument."""
    out, gap, seen_any = 0, 0, False
    for r in ARG:
        if mask & (1 << r):
            if seen_any and gap >= 2:
                break
            out |= 1 << r
            seen_any, gap = True, 0
        elif seen_any:
            gap += 1
    return out


def count(mask):
    """Parameters a C signature needs to cover the highest register in mask (a0 = 1)."""
    n = 0
    for k, r in enumerate(ARG):
        if mask & (1 << r):
            n = k + 1
    return n


# --- the decomp C -------------------------------------------------------------------------
DEF_RE = re.compile(r'^(?:extern\s+"C"\s+)?(?:static\s+)?(?:inline\s+)?[A-Za-z_][\w\s\*&:<>]*?\b(\w+)\s*\(([^;{}]*)\)\s*(?:throw\(\))?\s*\{', re.M)
ADDR_RE = re.compile(r"^func_([0-9A-Fa-f]{8})$")


_adhoc = None


def adhoc_addrs():
    """(directory, adhoc__<method>) -> address: script natives registered by a class whose source
    sits in the same directory (config/adhoc_methods.txt names them by class, the source by method)."""
    global _adhoc
    if _adhoc is None:
        _adhoc = {}
        src = port_link.UPSTREAM / "src"
        where = {}
        for f in src.rglob("*.c*"):
            where.setdefault(port_source.aliases().get(f.stem, f.stem), f.parent.relative_to(src).as_posix())
        for line in (port_link.UPSTREAM / "config" / "adhoc_methods.txt").read_text(errors="replace").splitlines():
            parts = line.split()
            if len(parts) == 3 and not line.startswith("#") and parts[2].startswith("0x") and parts[0] in where:
                _adhoc.setdefault((where[parts[0]], "adhoc__" + parts[1]), int(parts[2], 16))
    return _adhoc


def addr_of(name, rel=None):
    m = ADDR_RE.match(name)
    if m:
        return int(m.group(1), 16)
    if rel and name.startswith("adhoc__"):
        a = adhoc_addrs().get((Path(rel).parent.as_posix(), name))
        if a:
            return a
    v = SYMS.get(name)
    return v[0] if v and v[1] == "func" else None


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", lambda m: " " * len(m.group(0)), s, flags=re.S)
    return re.sub(r"//[^\n]*", lambda m: " " * len(m.group(0)), s)


def nparams(p):
    p = p.strip()
    if p in ("", "void"):
        return 0
    if "..." in p:
        return 99
    depth, n = 0, 1
    for ch in p:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        elif ch == "," and depth == 0:
            n += 1
    return n


def call_args(s, i):
    """Argument count of the call whose '(' is at s[i]; and the index after ')'."""
    depth, n, nonempty = 0, 1, False
    j = i
    while j < len(s):
        ch = s[j]
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return (n if nonempty else 0), j + 1
        elif ch == "," and depth == 1:
            n += 1
        elif depth >= 1 and not ch.isspace():
            nonempty = True
        j += 1
    return None, j


def bodies(text):
    """(name, params, body start, body end) of each function definition at file scope."""
    out = []
    for m in DEF_RE.finditer(text):
        name = m.group(1)
        if name in ("if", "while", "for", "switch", "return", "sizeof"):
            continue
        start = m.end() - 1
        depth, j = 0, start
        while j < len(text):
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        out.append((name, m.group(2), start, j))
    return out


def scan(paths, only):
    findings = []
    for path in paths:
        try:
            text = strip_comments(path.read_text(errors="replace"))
        except OSError:
            continue
        for name, params, b0, b1 in bodies(text):
            # trust a name only when it is an address, a Class__method, or the file's own name
            # (a C++ method spelled `read` is not libc's read)
            if not (ADDR_RE.match(name) or "__" in name or name == path.stem):
                continue
            f = addr_of(name)
            if f is None or not (CODE_LO <= f < CODE_HI):
                continue
            if only and name not in only:
                continue
            need = reads(f)
            have = nparams(params)
            if have < count(need) and have != 99:
                findings.append({"kind": "signature", "file": str(path.relative_to(ROOT)), "function": name,
                                 "addr": f, "have": have, "need": count(need),
                                 "regs": [NAMES[r] for r in ARG if need & (1 << r)]})
            # calls from f: the strongest pass-through need per callee address
            per_callee = {}
            for a, g, pt in SITES.get(f, []):
                if pt:
                    per_callee[g] = per_callee.get(g, 0) | pt
            if not per_callee:
                continue
            body = text[b0:b1]
            for cm in re.finditer(r"\b(\w+)\s*\(", body):
                cal = cm.group(1)
                g = addr_of(cal)
                if g is None or g not in per_callee:
                    continue
                pre = body[max(0, cm.start() - 40):cm.start()]
                if re.search(r"(extern|struct|typedef)\s[^;]*$", pre):
                    continue
                n, _ = call_args(body, cm.end() - 1)
                if n is None:
                    continue
                want = count(per_callee[g])
                if n < want:
                    line = text.count("\n", 0, b0 + cm.start()) + 1
                    findings.append({"kind": "call", "file": str(path.relative_to(ROOT)), "line": line,
                                     "function": name, "addr": f, "callee": cal, "callee_addr": g,
                                     "have": n, "need": want,
                                     "passthrough": [NAMES[r] for r in ARG if per_callee[g] & (1 << r)]})
    return findings


def main():
    args = sys.argv[1:]
    out = None
    if "--json" in args:
        k = args.index("--json")
        out = args[k + 1]
        del args[k:k + 2]
    only = set(args)
    roots = [ROOT / "build" / "game" / "src"]
    paths = [p for r in roots for p in r.rglob("*") if p.suffix in (".c", ".cpp")]
    sys.setrecursionlimit(20000)
    findings = scan(paths, only)
    findings.sort(key=lambda x: (x["file"], x.get("line", 0)))
    for x in findings:
        if x["kind"] == "signature":
            print(f'{x["file"]}: {x["function"]} (0x{x["addr"]:06X}) takes {x["have"]}, reads {", ".join(x["regs"])}')
        else:
            print(f'{x["file"]}:{x["line"]}: {x["function"]} calls {x["callee"]} with {x["have"]}, '
                  f'passes through {", ".join(x["passthrough"])}')
    sig = sum(1 for x in findings if x["kind"] == "signature")
    print(f"{len(findings)} findings: {sig} signatures, {len(findings) - sig} calls", file=sys.stderr)
    if out:
        Path(out).write_text(json.dumps(findings, indent=1))


if __name__ == "__main__":
    main()


# --- the fixer (tools/port_import.py runs it on each imported source) ---------------------
SKIP_FILE = ROOT / "tools" / "passthrough_skip.txt"
WIDE = re.compile(r"\b(u128|s128|DWtype|UDWtype|long\s+long|s64|u64|double|f64)\b(?!\s*\*)")
_skip = None
PARAM_NAME = re.compile(r"(\w+)\s*(?:\[[^\]]*\])?\s*$")
DECL_PREFIX = re.compile(r'^\s*(?:extern\s+(?:"C"\s+)?)?(?:static\s+)?(?:inline\s+)?(?:const\s+)?'
                         r'(?:struct\s+|unsigned\s+|signed\s+)?[A-Za-z_]\w*(?:\s+[A-Za-z_]\w*)*[\s\*&]+$')


NOT_A_TYPE = re.compile(r"^[ \t]*(?:return|else|do|case[^:]*:|goto|throw|delete|new|sizeof)\b")


def skipped(rel):
    global _skip
    if _skip is None:
        _skip = set()
        if SKIP_FILE.exists():
            _skip = {l.strip() for l in SKIP_FILE.read_text().splitlines() if l.strip() and not l.startswith("#")}
    return rel in _skip


def split_params(p):
    p = p.strip()
    if p in ("", "void"):
        return []
    out, depth, cur = [], 0, ""
    for ch in p:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip()); cur = ""
        else:
            cur += ch
    out.append(cur.strip())
    return out


def param_name(prm):
    """The name a parameter declares, if it is a plain scalar or pointer (else None)."""
    if "(" in prm or "..." in prm or "&" in prm:
        return None
    if re.search(r"\b(float|double|long\s+long|s64|u64|f32|f64)\b", prm) and "*" not in prm:
        return None
    m = PARAM_NAME.search(prm)
    if not m or m.group(1) in ("int", "s32", "u32", "void", "char", "unsigned", "short", "long") or "[" in prm:
        return None
    return m.group(1)


LINE_BREAKS = "\n"  # float_order.py widens this: a prototype after `struct S{...};` on the same line


def declarations(clean, name, breaks=None):
    """(start of params, end of params) of every prototype of name in the (comment-free) text."""
    out = []
    for m in re.finditer(r"\b" + name + r"\s*\(", clean):
        ls = max(clean.rfind(c, 0, m.start()) for c in (breaks or LINE_BREAKS)) + 1
        pre = clean[ls:m.start()]
        if not DECL_PREFIX.match(pre) or re.match(r"\s*(return|else|case|goto)\b", pre):
            continue
        n, end = call_args(clean, m.end() - 1)
        if n is None:
            continue
        rest = clean[end:end + 40]
        if not re.match(r"\s*(?:throw\s*\(\s*\)\s*)?(?:__asm__\s*\([^)]*\)\s*)?;", rest):
            continue
        out.append((m.end(), end - 1))
    return out


def fix_text(text, is_c, rel=""):
    """Rewrite the definitions and calls of one source per the asm. Returns (text, changes)."""
    if skipped(rel):
        return text, 0
    clean = strip_comments(text)
    edits = []  # (start, end, replacement)
    widen = {}  # callee name -> parameter count its prototypes here must accept
    defined_here = {}
    changes = 0
    for name, params, b0, b1 in bodies(clean):
        if not (ADDR_RE.match(name) or "__" in name or name == Path(rel).stem):
            continue
        f = addr_of(name, rel)
        if f is None or not (CODE_LO <= f < CODE_HI):
            continue
        hs = clean.rfind("\n", 0, max(0, clean.rfind("\n", 0, max(0, b0 - len(params) - 1))))
        head = clean[hs + 1:b0]
        mangled = not is_c and 'extern "C"' not in head and not re.search(r'extern\s+"C"\s*\{', clean[:b0])
        plist = split_params(params)
        if any("..." in p or WIDE.search(p) for p in plist):
            continue  # varargs, or 64/128-bit values whose register use the count can't follow
        need = count(reads(f))
        names = [param_name(p) for p in plist]
        # the parameter list's position in the original text
        pe = clean.rfind(")", 0, b0)
        ps = pe - len(params)
        member = re.search(r"::\s*" + name + r"\s*\($", clean[max(0, ps - len(name) - 80):ps])
        if len(plist) < need and (not mangled or (ADDR_RE.match(name) and not member)):
            first = not is_c and not any(s < ps for s, _ in declarations(clean, name))
            add = [f"int gt4_p{k}" + (" = 0" if first else "") for k in range(len(plist), need)]
            names += [f"gt4_p{k}" for k in range(len(plist), need)]
            edits.append((ps, pe, ", ".join([p for p in plist] + add)))
            defined_here[name] = need
            changes += 1
        # calls whose missing arguments are this function's untouched incoming registers
        per_callee = {}
        for a, g, pt in SITES.get(f, []):
            if pt:
                per_callee[g] = per_callee.get(g, 0) | pt
        if not per_callee:
            continue
        for cm in re.finditer(r"\b(\w+)\s*\(", clean[b0:b1]):
            cal = cm.group(1)
            g = addr_of(cal)
            if g is None or g not in per_callee:
                continue
            at = b0 + cm.end() - 1
            ls = clean.rfind("\n", 0, b0 + cm.start()) + 1
            if DECL_PREFIX.match(clean[ls:b0 + cm.start()]) and not NOT_A_TYPE.match(clean[ls:b0 + cm.start()]):
                continue  # a local prototype, not a call (`return f(x)` is a call: the tail-call wrappers)
            n, end = call_args(clean, at)
            want = count(per_callee[g])
            if n is None or n >= want:
                continue
            extra = []
            for k in range(n, want):
                r = ARG[k]
                if per_callee[g] & (1 << r):
                    if k >= len(names) or names[k] is None:
                        extra = None
                        break
                    extra.append(f"(int)({names[k]})" if not names[k].startswith("gt4_p") else names[k])
                else:
                    extra.append("0")
            if not extra:
                continue
            decls = declarations(clean, cal)
            if not decls and not is_c:
                continue  # C++ needs a prototype; none here to widen
            if not is_c and not ADDR_RE.match(cal) and any('extern "C"' not in clean[clean.rfind("\n", 0, s) + 1:s] for s, _ in decls):
                # a C++-linkage prototype: more parameters would change its mangled name (port_link
                # sends a mangled func_XXXXXXXX reference to the C symbol whatever its parameters)
                continue
            insert = ("" if n == 0 else ", ") + ", ".join(extra)
            edits.append((end - 1, end - 1, insert))
            widen[cal] = max(widen.get(cal, 0), want)
            changes += 1
    # prototypes: a callee takes the extra (int) arguments after its own; a function defined here
    # matches its new definition
    for name, want in list(widen.items()) + list(defined_here.items()):
        for s, e in declarations(clean, name):
            if any(s <= x < e or x == s for x, _, _ in edits if x != e):
                pass
            plist = split_params(clean[s:e])
            if any("..." in p for p in plist):
                continue
            if is_c and clean[s:e].strip() == "":
                continue  # unprototyped: takes anything
            k = len(plist)
            target = max(want, defined_here.get(name, 0))
            if k >= target:
                continue
            if name in defined_here:
                first = not is_c and s == min(x for x, _ in declarations(clean, name))
                new = ", ".join(plist + [f"int gt4_p{j}" + (" = 0" if first else "") for j in range(k, target)])
            else:
                new = ", ".join(plist + ["int"] * (target - k)) if plist or not is_c else ", ".join(["int"] * target)
            edits.append((s, e, new))
    if not edits:
        return text, 0
    # apply from the end; drop overlapping edits (keep the first seen)
    edits.sort(key=lambda x: (x[0], x[1]))
    out, last = [], len(text)
    for s, e, rep in sorted(set(edits), key=lambda x: (-x[0], -x[1])):
        if e > last:
            continue
        out.append(text[e:last]); out.append(rep); last = s
    out.append(text[:last])
    return "".join(reversed(out)), changes


# --- 64-bit parameter widths ----------------------------------------------------------------
# On the EE a 64-bit argument is one register; on x86 it is two stack slots, so a caller whose
# prototype declares it 32-bit (or vice versa) shifts every later argument.
_wide_defs = None
WIDE_CONFLICTS = set()
INTISH = re.compile(r"^\s*(?:const\s+)?(?:unsigned\s+|signed\s+)?(?:int|s32|u32|long|short|char|s16|u16|s8|u8|bool|unsigned)\b[^*]*$")


def wideness(plist):
    return tuple(bool(WIDE.search(p)) for p in plist)


def wide_defs():
    """name -> (per-parameter wideness, parameter list) of every file-scope definition in the
    decomp whose name is func_XXXXXXXX or contains "__", from a scan of all the sources."""
    global _wide_defs
    if _wide_defs is not None:
        return _wide_defs
    _wide_defs = {}
    src = port_link.UPSTREAM / "src"
    for f in src.rglob("*.c*"):
        try:
            clean = strip_comments(port_source.native_text(f.read_text(encoding="utf-8", errors="replace")))
        except OSError:
            continue
        for name, params, b0, b1 in bodies(clean):
            if not (ADDR_RE.match(name) or "__" in name):
                continue
            plist = split_params(params)
            if any("..." in p for p in plist):
                continue
            _wide_defs.setdefault(name, (wideness(plist), plist))
    return _wide_defs


_wide_defs_ov = None


def wide_defs_overrides():
    """wide_defs(), except that a function the port overrides takes the override's parameter widths:
    an override that widened a parameter to 64 bits (a DB id the decomp typed int) is the definition
    that gets linked, so the decomp's callers must pass 64 bits too. Widths only: the float parameter
    order (float_order) still follows the decomp's definitions."""
    global _wide_defs_ov
    if _wide_defs_ov is not None:
        return _wide_defs_ov
    base = wide_defs()
    _wide_defs_ov = dict(base)
    overrides = Path(__file__).resolve().parent.parent / "src" / "game" / "override"
    for f in overrides.rglob("*.c*"):
        try:
            clean = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        except OSError:
            continue
        for name, params, b0, b1 in bodies(clean):
            if name not in base:
                continue
            plist = split_params(params)
            if any("..." in p for p in plist) or len(plist) != len(base[name][0]):
                continue
            _wide_defs_ov[name] = (wideness(plist), plist)
    return _wide_defs_ov


def fix_wide_protos(text, is_c, rel=""):
    """Prototypes in text whose 64-bit parameter pattern differs from the function's definition
    elsewhere take the definition's widths (int <-> long long). Returns (text, changes)."""
    clean = strip_comments(text)
    defs = wide_defs_overrides()
    edits = []
    for m in re.finditer(r"\b(func_[0-9A-Fa-f]{8}|pglu?[A-Z]\w*|\w+__\w+)\s*\(", clean):
        name = m.group(1)
        d = defs.get(name)
        if not d or not any(d[0]):
            if not d or not any(wideness(split_params(clean[m.end():clean.find(")", m.end())]))):
                continue
        for s, e in declarations(clean, name):
            if s != m.end():
                continue
            plist = split_params(clean[s:e])
            if len(plist) != len(d[0]) or wideness(plist) == d[0]:
                continue
            if any(want and not WIDE.search(p) and not INTISH.search(p) for p, want in zip(plist, d[0])):
                import wide_wrap
                w = wide_wrap.wrapper(clean, name, s, e, plist, d[0], is_c, declarations, INTISH, WIDE)
                if w:
                    edits.append(w)
                else:
                    WIDE_CONFLICTS.add(name)  # a pointer or struct where the definition takes 64 bits: the definition is suspect
                continue
            new = []
            for p, want in zip(plist, d[0]):
                if want and not WIDE.search(p):
                    p = re.sub(r"\b(?:unsigned\s+|signed\s+)?(?:int|s32|u32|long|short|char|s16|u16|s8|u8)\b", "long long", p, count=1) if re.search(r"\b(?:int|s32|u32|long|short|char|s16|u16|s8|u8)\b", p) else "long long"
                elif not want and WIDE.search(p):
                    p = WIDE.sub("int", p, count=1)
                new.append(p)
            edits.append((s, e, ", ".join(new)))
    if not edits:
        return text, 0
    out, last = [], len(text)
    for s, e, rep in sorted(set(edits), key=lambda x: -x[0]):
        if e > last:
            continue
        out.append(text[e:last]); out.append(rep); last = s
    out.append(text[:last])
    return "".join(reversed(out)), len(edits)
