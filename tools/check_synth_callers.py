#!/usr/bin/env python3
"""Recompiled functions whose signature gen_recomp.py worked out itself (tools/recomp_synth_sigs.json:
integers, then the floats the code reads) against the C declarations their decomp callers use.
C++ callers link straight to the recompiled body (build/game/gen/alternates.c), so a declaration
with a different number of integers before the floats hands them over in the wrong stack slots
(func_0049F7A0 declared func_0049F658(float, float, float); the row said eight integers first).
Fix with a SIG_EXTRA row in gen_recomp.py once the code's register reads agree with the caller.

Usage: py -3 tools/check_synth_callers.py"""
import json, re, pathlib, sys
ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = [ROOT / "build/game/src", ROOT / "src/game/override"]
rows = json.loads((ROOT / "tools/recomp_synth_sigs.json").read_text())
FL = re.compile(r"^\s*(?:const\s+)?(?:f32|float)\b[^*]*$")
files = [f for d in SRC for f in list(d.rglob("*.c")) + list(d.rglob("*.cpp"))]
texts = {f: f.read_text(errors="replace") for f in files}
# what the recompiled body really takes (a SIG_EXTRA row in gen_recomp.py overrides a stale one
# here): its parameters in order, integers 'i' and floats 'f', the unread integer slots dropped
gen = "".join(f.read_text(errors="replace") for f in (ROOT / "src/game/runtime").glob("recomp_gen*.c"))
def body_sig(addr, row):
    m = re.search(r"^int gr_" + addr + r"_\d+\(([^)]*)\)", gen, re.M)
    if not m:
        return row
    kinds = "".join("f" if p.strip().endswith("_in") else "i" for p in m.group(1).split(","))
    return kinds[:kinds.rfind("f") + 1]
hits = 0
for addr, (_, sig, name) in sorted(rows.items()):
    sig = body_sig(addr, sig)
    # a declaration: a return type in front (not a call's `return`, `=` or argument list), the
    # parameters with nested parentheses allowed (a function-pointer parameter)
    proto = re.compile(r"(?:^|[;}\s])(?!return\b)(?:void|s32|u32|int|f32|float|char|bool|\w+\s*\*)\s*\b"
                       + re.escape(name) + r"\s*\(((?:[^;{}()]|\([^()]*\))*)\)\s*(?:throw\s*\(\s*\))?\s*;")
    for f, t in texts.items():
        if f.stem == name:
            continue
        for m in proto.finditer(t):
            ps = [p for p in re.split(r",(?![^()]*\))", m.group(1)) if p.strip() and p.strip() != "void"]
            if not ps:
                continue
            decl = "".join("f" if FL.match(p) else "i" for p in ps)
            if decl != sig:
                hits += 1
                print(f"{f.relative_to(ROOT)}: {name} declared '{decl}', recompiled as '{sig}'")
print(f"{hits} mismatched declarations", file=sys.stderr)
