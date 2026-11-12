#!/usr/bin/env python3
"""Finds decomp calls that pass fewer arguments than the callee's definition takes, where a
missing parameter is a float.

gcc 2.96 code often hands its own incoming f12.. straight on to a callee without touching the
register (the float twin of what tools/check_passthrough.py covers for a0..t3), and the decomp
then writes the call with fewer arguments, usually against a `(...)` or narrower declaration.
On the PS2 the register still held the right value; natively the callee reads a stack slot
that holds something else (an angle advanced by a pointer's bits read as a float, say).

Usage: py -3 tools/check_short_float_calls.py
Prints: file: caller -> callee (n of m arguments; missing float parameter k) and the caller's
own float parameters, the usual source of the missing value."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
DEF = re.compile(r'^(?:extern\s+"C"\s+)?(?:static\s+)?[\w \t\*]+?\b(func_[0-9A-F]{8})\s*\(([^()]*)\)\s*(?:throw\(\)\s*)?\{', re.M)
FLOATS = {"float", "f32", "double", "f64"}


def params(p):
    p = p.strip()
    if p in ("", "void"):
        return []
    out = []
    for part in p.split(","):
        part = part.strip()
        if part == "...":
            out.append("...")
            continue
        words = re.findall(r"\w+", part)
        out.append("float" if any(w in FLOATS for w in words) and "*" not in part else "int")
    return out


def split_args(s):
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur)
    return out


def calls(body):
    """(callee, argument count) for each call of a func_XXXXXXXX in body"""
    for m in re.finditer(r"\b(func_[0-9A-F]{8})\s*\(", body):
        i, depth = m.end(), 1
        while i < len(body) and depth:
            depth += {"(": 1, ")": -1}.get(body[i], 0)
            i += 1
        yield m.group(1), len(split_args(body[m.end():i - 1]))


def main():
    files = sorted(SRC.rglob("*.c*"))
    defs = {}
    texts = {}
    for f in files:
        t = f.read_text(encoding="utf-8", errors="replace")
        texts[f] = t
        for m in DEF.finditer(t):
            ps = params(m.group(2))
            if "..." not in ps:
                defs.setdefault(m.group(1), ps)
    n = 0
    for f, t in texts.items():
        for m in DEF.finditer(t):
            caller = m.group(1)
            own = params(m.group(2))
            # the body: up to the matching brace
            i, depth = m.end(), 1
            while i < len(t) and depth:
                depth += {"{": 1, "}": -1}.get(t[i], 0)
                i += 1
            for callee, argc in calls(t[m.end():i]):
                ps = defs.get(callee)
                if not ps or argc >= len(ps):
                    continue
                missing = [k for k in range(argc, len(ps)) if ps[k] == "float"]
                if not missing:
                    continue
                n += 1
                ownf = [k for k, p in enumerate(own) if p == "float"]
                print(f"{f.relative_to(SRC)}: {caller} -> {callee} ({argc} of {len(ps)} arguments; "
                      f"missing float parameter {missing}); caller's floats {ownf}")
    print(f"{n} short calls", file=sys.stderr)


if __name__ == "__main__":
    main()
