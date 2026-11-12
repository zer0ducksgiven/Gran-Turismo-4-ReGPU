#!/usr/bin/env python3
"""Fixes the decomp calls tools/check_short_float_calls.py reports where the asm shows a float
pass-through: F calls G with fewer arguments than G takes, the missing ones are floats, and F
hands G its own incoming float registers untouched (no write to that $f12.. register, and no
other call, between F's entry and the call). The call gets F's own float parameters appended.
G's declaration in that file: a prototype with fewer parameters gets `float` ones appended;
through a `(...)` one a float would travel as a double, so the value is passed in a one-float
struct instead (4 bytes on the stack, where the callee reads its float).

Each changed file is written to src/game/override/<rel> too, so a re-import keeps it. Other
findings are listed for a manual look.
Usage: py -3 tools/fix_float_passthrough.py [--dry]"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
sys.path.insert(0, str(ROOT / "tools"))
import check_short_float_calls as C  # noqa: E402

HELPER = ("typedef struct { float f; } gt4_va_f32_t; /* a float through `...`: 4 bytes, not a double */\n"
          "static inline gt4_va_f32_t gt4_va_f32(float f) { gt4_va_f32_t r; r.f = f; return r; }\n")


def word(a):
    return struct.unpack_from("<I", ram, a)[0]


def float_writes(w):
    """FPU registers instruction w writes"""
    op = w >> 26
    if op == 0x31:  # lwc1
        return {w >> 16 & 31}
    if op == 0x11:
        rs = w >> 21 & 31
        if rs == 0x04:  # mtc1
            return {w >> 11 & 31}
        if rs in (0x10, 0x14):  # .s / .w arithmetic, moves, conversions (not compares)
            if rs == 0x10 and (w & 63) >= 0x30:
                return set()
            return {w >> 6 & 31}
    return set()


def is_call(w):
    op = w >> 26
    return op == 3 or (op == 0 and (w & 63) == 9)  # jal, jalr


def passthrough_regs(f_addr, g_addr):
    """for each jal G in F (scanning from F's entry to its first jr ra), the FPU argument
    registers untouched since entry (an earlier call clobbers them all)"""
    out, written, a = [], set(), f_addr
    for _ in range(0x2000):
        w = word(a)
        if w == 0x0C000000 | (g_addr >> 2):
            slot = float_writes(word(a + 4))  # the delay slot runs before the call
            out.append(set(range(12, 20)) - written - slot)
            written |= set(range(32))
            a += 8
            continue
        if is_call(w):
            written |= set(range(32))
        written |= float_writes(w)
        if w == 0x03E00008:
            break
        a += 4
    return out


def decl_re(callee):
    return re.compile(r'^(\s*(?:extern\s+"C"\s+)?(?:static\s+)?(?!return\b)[A-Za-z_][\w \t\*]*?[\s\*]'
                      + callee + r'\s*)\(([^()]*)\)(\s*(?:throw\(\)\s*)?;)', re.M)


def short_call_edits(body, callee, argc):
    """(start, end, args) of each call of callee in body with argc arguments"""
    out = []
    for mm in re.finditer(r"\b" + callee + r"\s*\(", body):
        j, d = mm.end(), 1
        while d:
            d += {"(": 1, ")": -1}.get(body[j], 0)
            j += 1
        args = body[mm.end():j - 1]
        if len(C.split_args(args)) == argc:
            out.append((mm.end(), j - 1, args))
    return out


def main():
    dry = "--dry" in sys.argv
    files = sorted(SRC.rglob("*.c*"))
    texts = {f: f.read_text(encoding="utf-8", errors="replace") for f in files}
    defs = {}
    for f, t in texts.items():
        for m in C.DEF.finditer(t):
            ps = C.params(m.group(2))
            if "..." not in ps and m.group(1) not in defs:
                defs[m.group(1)] = ps
    fixed, manual = 0, []
    for f, t in texts.items():
        new = t
        for m in list(C.DEF.finditer(t)):
            caller = m.group(1)
            own_raw = [p.strip() for p in m.group(2).split(",")] if m.group(2).strip() not in ("", "void") else []
            own = C.params(m.group(2))
            own_floats = [k for k, p in enumerate(own) if p == "float"]
            i, depth = m.end(), 1
            while i < len(t) and depth:
                depth += {"{": 1, "}": -1}.get(t[i], 0)
                i += 1
            body = t[m.end():i]
            for callee, argc in sorted(set(C.calls(body))):
                ps = defs.get(callee)
                if not ps or argc >= len(ps):
                    continue
                missing = list(range(argc, len(ps)))
                if not any(ps[k] == "float" for k in missing):
                    continue
                why = None
                if any(ps[k] != "float" for k in missing):
                    why = "an integer parameter is missing too"
                ords = [sum(1 for q in ps[:k] if q == "float") for k in missing]
                if not why and any(o >= len(own_floats) for o in ords):
                    why = "the caller has no float parameter for it"
                if not why:
                    sites = passthrough_regs(int(caller[5:], 16), int(callee[5:], 16))
                    if not sites:
                        why = "no direct call in the asm"
                    elif not all(all(12 + o in s for o in ords) for s in sites):
                        why = "the asm writes the register before the call"
                if why:
                    manual.append(f"{f.relative_to(SRC)}: {caller} -> {callee}: {why}")
                    continue
                if body not in new:
                    manual.append(f"{f.relative_to(SRC)}: {caller} -> {callee}: body changed by an earlier fix")
                    continue
                names = [re.findall(r"\w+", own_raw[own_floats[o]])[-1] for o in ords]
                dm = decl_re(callee).search(new)
                variadic = dm is None or "..." in dm.group(2) or (f.suffix == ".c" and dm.group(2).strip() == "")
                b = body
                for s, e, args in reversed(short_call_edits(body, callee, argc)):
                    extra = [("gt4_va_f32(%s)" % n) if variadic else n for n in names]
                    b = b[:s] + args + (", " if args.strip() else "") + ", ".join(extra) + b[e:]
                new = new.replace(body, b, 1)
                body = b
                if variadic:
                    if "gt4_va_f32_t" not in new:
                        k = 0
                        for mm in re.finditer(r'^#(?:include|define)[^\n]*\n', new, re.M):
                            k = mm.end()
                        new = new[:k] + HELPER + new[k:]
                else:
                    have = [q.strip() for q in dm.group(2).split(",")] if dm.group(2).strip() not in ("", "void") else []
                    new = new[:dm.start(2)] + ", ".join(have + ["float"] * (len(ps) - len(have))) + new[dm.end(2):]
                fixed += 1
                print(f"fixed {f.relative_to(SRC)}: {caller} -> {callee} + {', '.join(names)}" + (" (through ...)" if variadic else ""))
        if new != t and not dry:
            f.write_text(new, encoding="utf-8")
            o = OVERRIDE / f.relative_to(SRC)
            o.parent.mkdir(parents=True, exist_ok=True)
            o.write_text(new, encoding="utf-8")
    print(f"{fixed} fixed; {len(manual)} for a manual look:")
    for x in manual:
        print("  " + x)


if __name__ == "__main__":
    main()
