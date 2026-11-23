#!/usr/bin/env python3
"""Decomp/override declarations of a function whose parameter layout disagrees with its definition.

Natively every argument travels on the stack in declaration order, so a caller that declares
func(void *, void *, float) for a definition func(short *, float) hands the callee the second pointer
as its float (func_00357700 -> func_0034EA08: the engine friction torque became ~1e-38 and every
automatic upshift hung at the rev limit). On the EE the extra a1 was harmless.

A mismatch only matters for what the definition reads, so the parameter kinds ('i' integer/pointer,
'f' float, 'd' 64-bit) are compared up to the definition's last float or 64-bit parameter; int-only
definitions are left out (the port pads definitions with unread int slots; --all lists them).
Variadic or empty-parenthesised declarations are skipped.

Usage: py -3 tools/check_decl_vs_def.py [--all]   (--all also lists int-count-only differences)"""
import re, sys, pathlib
ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC, OVR = ROOT / "build/game/src", ROOT / "src/game/override"
ALL = "--all" in sys.argv

files = {}
for d in (SRC, OVR):
    for f in list(d.rglob("*.c")) + list(d.rglob("*.cpp")):
        files[f.relative_to(d).as_posix()] = f   # an override replaces the imported file
texts = {rel: f.read_text(errors="replace") for rel, f in files.items()}

FL = re.compile(r"^\s*(?:const\s+)?(?:f32|float)\b[^*\[]*$")
WIDE = re.compile(r"^\s*(?:const\s+)?(?:s64|u64|long\s+long|unsigned\s+long\s+long|double|f64)\b[^*\[]*$")
RET = r"(?:extern\s+\"C\"\s+)?(?:static\s+)?(?:inline\s+)?(?:const\s+)?(?:unsigned\s+|signed\s+)?(?:struct\s+)?(?!(?:else|return|do|case|goto|sizeof)\b)\w+\s*\**\s*"  # a type, not `else f(...);`
PARAMS = r"\(((?:[^;{}()]|\([^()]*\))*)\)"


def kinds(params):
    ps = [p.strip() for p in re.split(r",(?![^()]*\))", params)]
    ps = [p for p in ps if p and p != "void"]
    if any(p == "..." for p in ps):
        return None
    # drop default-valued port padding params (`int gt4_p1 = 0`): they are real stack slots, keep them
    return "".join("f" if FL.match(p) else "d" if WIDE.match(p) else "i" for p in ps)


defs = {}
for rel, t in texts.items():
    name = pathlib.PurePosixPath(rel).stem
    m = re.search(r"(?:^|\n)" + RET + r"\b" + re.escape(name) + r"\s*" + PARAMS + r"\s*(?:throw\s*\(\s*\))?\s*\{", t)
    if m:
        k = kinds(m.group(1))
        if k is not None:
            defs[name] = (k, rel)

hits = 0
declre = re.compile(r"(?:^|[;}\n])\s*(?!return\b)" + RET + r"\b(func_[0-9A-F]{8}|\w+__\w+)\s*" + PARAMS + r"\s*(?:throw\s*\(\s*\))?\s*;")
for rel, t in sorted(texts.items()):
    me = pathlib.PurePosixPath(rel).stem
    for m in declre.finditer(t):
        name = m.group(1)
        if name == me or name not in defs:
            continue
        if not m.group(2).strip():
            continue  # () : unprototyped in C
        k = kinds(m.group(2))
        if k is None:
            continue
        dk, drel = defs[name]
        if k == dk:
            continue
        # what the definition reads up to its last float/64-bit parameter must line up; int-only
        # differences are mostly the port's padding slots (`int gt4_p1 = 0`), and floats the caller
        # adds past what the definition takes are never read
        lastf = max(dk.rfind("f"), dk.rfind("d"))
        bad = lastf >= 0 and k[:lastf + 1] != dk[:lastf + 1]
        if bad or ALL:
            hits += 1
            print(f"{rel}: {name} declared '{k}', defined '{dk}' in {drel}" + ("" if bad else "  (ints only)"))
print(f"{hits} mismatched declarations", file=sys.stderr)
