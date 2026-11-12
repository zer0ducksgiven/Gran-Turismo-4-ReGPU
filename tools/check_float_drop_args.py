"""Calls whose prototype has float parameters but fewer integer ones than the registers the
callee reads, where the caller passes those registers through untouched (func_00476BC0 called
`func_00476B78(f32)` while the setter takes a0 = this first). check_passthrough.py counts the
float as an argument and misses these. Lists them: file, caller, callee, missing registers."""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent)); sys.setrecursionlimit(20000)
import check_passthrough as c
SRC = c.ROOT / "build" / "game" / "src"
PROTO = re.compile(r"\b(func_[0-9A-F]{8})\s*\(([^;{}()]*)\)\s*(?:throw\s*\(\s*\))?\s*;")
FL = re.compile(r"^\s*(?:const\s+)?(?:f32|float)\b[^*]*$")
hits = 0
for f in sorted(list(SRC.rglob("*.c")) + list(SRC.rglob("*.cpp"))):
    t = c.strip_comments(f.read_text(errors="replace"))
    stem = f.stem
    if not re.match(r"func_[0-9A-F]{8}$", stem):
        continue
    caller = int(stem[5:], 16)
    try:
        c.reads(caller)
    except Exception:
        continue
    for m in PROTO.finditer(t):
        ps = [p for p in m.group(2).split(",") if p.strip() and p.strip() != "void"]
        if not any(FL.match(p) for p in ps):
            continue
        nint = sum(1 for p in ps if not FL.match(p))
        g = int(m.group(1)[5:], 16)
        for a, callee, pt in c.SITES.get(caller, []):
            if callee == g and c.count(pt) > nint:
                hits += 1
                print(f"{f.relative_to(SRC)}: {stem} -> {m.group(1)} declared ({m.group(2).strip()}) takes {nint} ints, passes through {c.count(pt)}")
                break
print(f"{hits} calls", file=sys.stderr)
