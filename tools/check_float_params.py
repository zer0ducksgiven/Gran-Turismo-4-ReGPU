#!/usr/bin/env python3
"""Finds functions whose definition and callers disagree about where the float parameters are.

On the EE a float argument travels in f12.. whatever integer arguments surround it, so a draft
that drops an unused `this` (or declares an int where a float is passed) still worked there. On
x86 every argument is a stack slot, and the callee then reads the wrong one. Reports each
extern "C" definition whose float positions differ from a non-variadic declaration of the same
name in another file.

Usage: py -3 tools/check_float_params.py"""
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
SIG = re.compile(r'^(?:extern\s+"C"\s+)?(?:extern\s+)?([\w \t\*]+?)\b(func_[0-9A-F]{8}|\w+__\w+)\s*\(([^()]*)\)\s*(throw\(\)\s*)?([;{])', re.M)
FLOATS = {"float", "f32", "double", "f64"}


def kinds(params):
    params = params.strip()
    if params in ("", "void"):
        return ()
    out = []
    for p in params.split(","):
        p = p.strip()
        if p == "...":
            return None
        p = re.sub(r"=.*", "", p)
        if "*" in p or "&" in p or "[" in p:
            out.append("i")
            continue
        words = [w for w in re.findall(r"\w+", p) if w not in ("const", "volatile", "struct", "register")]
        if not words:
            return None
        t = words[0] if len(words) == 1 else " ".join(words[:-1])
        wide = t in ("long long", "unsigned long long", "s64", "u64")
        out.append("f" if t in FLOATS else "w" if wide else "i")
    return tuple(out)


def main():
    defs, decls = {}, defaultdict(set)
    for f in sorted(SRC.rglob("*")):
        if f.suffix not in (".c", ".cpp"):
            continue
        text = f.read_text(errors="replace")
        for m in SIG.finditer(text):
            if "return" in m.group(1) or "typedef" in m.group(1):
                continue
            k = kinds(m.group(3))
            if k is None:
                continue
            if m.group(5) == "{":
                defs[m.group(2)] = (k, f)
            else:
                decls[m.group(2)].add((k, f))
    n = 0
    for name, (k, f) in sorted(defs.items()):
        for dk, df in sorted(decls.get(name, ()), key=lambda x: str(x[1])):
            if df == f or dk == k:
                continue
            if "f" not in k and "f" not in dk:
                continue
            # compare argument slots: a wide value takes two
            slots = lambda ks: "".join("ww" if c == "w" else c for c in ks)
            a, b = slots(k), slots(dk)
            m = min(len(a), len(b))
            if a[:m] == b[:m] and "f" not in a[m:] + b[m:]:
                continue
            n += 1
            print(f"{name}: defined ({','.join(k)}) in {f.relative_to(SRC)}; declared ({','.join(dk)}) in {df.relative_to(SRC)}")
            break
    print(f"{n} float parameter mismatches")


if __name__ == "__main__":
    main()
