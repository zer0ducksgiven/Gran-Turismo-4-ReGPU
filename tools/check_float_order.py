"""Declarations of a function whose float and integer parameters come in a different order from
its definition (func_0040DD38 declared func_0040DC08 as (obj, float, float, out, out, out); the
definition takes (obj, out, out, out, float, float)). Same multiset of kinds, different order:
on the EE both work (floats travel in f12.., integers in a0..), natively the arguments land in
the wrong slots. Lists file, function, declared and defined orders."""
import re, sys
from pathlib import Path
SRC = Path(__file__).resolve().parent.parent / "build" / "game" / "src"
FL = re.compile(r"^\s*(?:const\s+)?(?:f32|float)\b[^*&]*$")
def kinds(ps):
    ps = [p.strip() for p in ps.split(",") if p.strip() and p.strip() != "void"]
    if any("..." in p or "=" in p for p in ps):
        return None
    return "".join("f" if FL.match(p) else "i" for p in ps)
DEF = re.compile(r"\b(func_[0-9A-F]{8})\s*\(([^;{}()]*)\)\s*(?:throw\s*\(\s*\)\s*)?\{")
DECL = re.compile(r"\b(func_[0-9A-F]{8})\s*\(([^;{}()]*)\)\s*(?:throw\s*\(\s*\)\s*)?;")
defs, decls = {}, []
for f in list(SRC.rglob("*.c")) + list(SRC.rglob("*.cpp")):
    t = f.read_text(errors="replace")
    for m in DEF.finditer(t):
        if m.group(1) == f.stem:
            k = kinds(m.group(2))
            if k:
                defs[m.group(1)] = k
    if "__gt4ford" in t:
        continue  # already reordered by tools/float_order.py
    for m in DECL.finditer(t):
        k = kinds(m.group(2))
        if k and "f" in k:
            decls.append((f, m.group(1), k))
n = 0
for f, name, k in decls:
    d = defs.get(name)
    if d and d != k and sorted(d) == sorted(k) and f.stem != name:
        n += 1
        print(f"{f.relative_to(SRC)}: {name} declared {k}, defined {d}")
print(f"{n} declarations", file=sys.stderr)
