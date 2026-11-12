#!/usr/bin/env python3
"""List EE FPU loads (lwc1) of static words whose exponent is 255.
On the EE these are ordinary large values (0x7FFFFFFF is the largest float); on x86 they are
NaN or infinity. Reads build/core/ram.bin; tracks `lui` + `lwc1 off(reg)` and gp-relative loads.
Usage: py -3 tools/scan_fpu_nonfinite_consts.py [TEXT_START TEXT_END]"""
import struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
start = int(sys.argv[1], 16) if len(sys.argv) > 1 else 0x100000
end = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x620000
hits = {}
lui = {}
for a in range(start, end, 4):
    w = struct.unpack_from("<I", ram, a)[0]
    op, rs, rt, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
    simm = imm - 0x10000 if imm & 0x8000 else imm
    if op == 0x0F:  # lui
        lui[rt] = (imm << 16, a)
    elif op == 0x09 and rs in lui and a - lui[rs][1] <= 32:  # addiu rt, rs, lo
        lui[rt] = ((lui[rs][0] + simm) & 0xFFFFFFFF, lui[rs][1])
    elif op == 0x31 and rs in lui and a - lui[rs][1] <= 48:  # lwc1
        t = (lui[rs][0] + simm) & 0xFFFFFFFF
        if t + 4 <= len(ram):
            v = struct.unpack_from("<I", ram, t)[0]
            if (v >> 23) & 0xFF == 0xFF:
                hits.setdefault((t, v), []).append(a)
    if w == 0x03E00008:
        lui = {}
n = 0
for (t, v), sites in sorted(hits.items()):
    n += len(sites)
    print(f"{t:08X} = {v:08X}  {len(sites)} load(s): " + " ".join(f"{s:08X}" for s in sites[:12]) + (" ..." if len(sites) > 12 else ""))
print(f"{len(hits)} constants, {n} load sites")
