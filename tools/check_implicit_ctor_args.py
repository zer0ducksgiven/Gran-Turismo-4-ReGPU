"""No-argument constructors bound to a game function (`Obj() __asm__("_func_X")`) whose function
takes more than `this` everywhere else it is declared: the decomp matched the EE code by letting
the argument registers pass through untouched, which cdecl does not do (func_004792F8 built its
base with func_0047D280 and no arguments: the base read a free heap block as its header)."""
import re, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
noarg = {}   # func name -> files declaring it as a no-arg constructor / method
arity = {}   # func name -> max parameter count in any plain declaration or definition
NOARG = re.compile(r'\b(\w+)\s*\(\s*(?:void)?\s*\)\s*(?:const\s*)?__asm__\("_(func_[0-9A-F]{8}|\w+)"\)')
DECL = re.compile(r'\b(func_[0-9A-F]{8})\s*\(([^;{()]*(?:\([^()]*\)[^;{()]*)*)\)\s*(?:throw\(\))?\s*[;{]')
texts = {}
for f in list(SRC.rglob("*.cpp")) + list(SRC.rglob("*.c")):
    t = f.read_text(errors="replace")
    texts[f] = t
    for m in NOARG.finditer(t):
        noarg.setdefault(m.group(2), set()).add(f)
    for m in DECL.finditer(t):
        a = m.group(2).strip()
        if a in ("", "void") or "..." in a:
            continue
        pre = t[max(0, m.start() - 40):m.start()]
        if re.search(r"(return|=|\(|,|&&|\|\||;)\s*$", pre) and not re.search(r"\b(void|int|s32|u32|char|float|f32|\*)\s*$", pre):
            continue  # a call, not a declaration
        n = a.count(",") + 1
        arity[m.group(1)] = max(arity.get(m.group(1), 0), n)
bad = 0
for name, files in sorted(noarg.items()):
    n = arity.get(name, 0)
    if n > 1:
        bad += 1
        print(f"{name}: declared with {n} parameters elsewhere, no-argument constructor in " + ", ".join(sorted(x.name for x in files)))
print(f"{bad} of {len(noarg)} bound no-argument constructors take arguments")
