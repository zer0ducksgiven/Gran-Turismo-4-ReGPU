#!/usr/bin/env python3
"""List EE FPU loads (lwc1) of static words whose exponent is 255.
On the EE these are ordinary large values (0x7FFFFFFF is the largest float); on x86 they are
NaN or infinity. Reads build/core/ram.bin; tracks `lui` (+ `addiu`) base registers through the
function until the register is overwritten or a call clobbers it, plus gp-relative loads.
--src also lists float/f32 `D_xxxxxxxx` globals named in build/game/src with such a value.
Usage: py -3 tools/scan_fpu_nonfinite_consts.py [TEXT_START TEXT_END] [--src]"""
import re, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
args = [a for a in sys.argv[1:] if not a.startswith("--")]
start = int(args[0], 16) if args else 0x100000
end = int(args[1], 16) if len(args) > 1 else 0x620000
SAVED = {16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30}  # s0-s7, gp, sp, fp survive calls


def nonfinite(t):
    if t + 4 > len(ram):
        return None
    v = struct.unpack_from("<I", ram, t)[0]
    return v if (v >> 23) & 0xFF == 0xFF else None


def written(w):
    """GPR the instruction writes, or None."""
    op, rt, rd = w >> 26, (w >> 16) & 31, (w >> 11) & 31
    if op == 0:
        return rd
    if op in (0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x18, 0x19) or 0x20 <= op <= 0x27 or op in (0x1A, 0x1B, 0x1E, 0x37):
        return rt
    if op == 0x10 or op == 0x11 or op == 0x12:  # mfc0 / mfc1 / qmfc2 write rt
        return rt if ((w >> 21) & 31) in (0, 1) else None
    if op == 0x1C:  # MMI
        return rd
    return None


hits = {}
lui = {}
for a in range(start, end, 4):
    w = struct.unpack_from("<I", ram, a)[0]
    op, rs, rt, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
    simm = imm - 0x10000 if imm & 0x8000 else imm
    if op == 0x31 and rs in lui:  # lwc1
        t = (lui[rs] + simm) & 0xFFFFFFFF
        v = nonfinite(t)
        if v is not None:
            hits.setdefault((t, v), []).append(a)
    if op == 0x0F:  # lui
        lui[rt] = imm << 16
        continue
    if op == 0x09 and rs in lui:  # addiu rt, rs, lo
        lui[rt] = (lui[rs] + simm) & 0xFFFFFFFF
        continue
    r = written(w)
    if r is not None:
        lui.pop(r, None)
    if op == 3 or (op == 0 and (w & 0x3F) == 9):  # jal / jalr: caller-saved registers are gone
        lui = {k: v for k, v in lui.items() if k in SAVED}
    if w == 0x03E00008:
        lui = {}
n = 0
for (t, v), sites in sorted(hits.items()):
    n += len(sites)
    print(f"{t:08X} = {v:08X}  {len(sites)} load(s): " + " ".join(f"{s:08X}" for s in sites[:12]) + (" ..." if len(sites) > 12 else ""))
print(f"{len(hits)} constants, {n} load sites")
if "--src" in sys.argv:
    seen = {}
    pat = re.compile(r"\b(?:float|f32)\s+D_([0-9A-Fa-f]{8})\b")
    for p in (ROOT / "build" / "game" / "src").rglob("*.c*"):
        for m in pat.finditer(p.read_text(errors="ignore")):
            t = int(m.group(1), 16)
            v = nonfinite(t)
            if v is not None:
                seen.setdefault(t, (v, p.relative_to(ROOT)))
    for t, (v, p) in sorted(seen.items()):
        print(f"src {t:08X} = {v:08X}  {p}")
    print(f"{len(seen)} source float globals")
