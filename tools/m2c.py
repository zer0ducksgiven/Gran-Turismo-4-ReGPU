#!/usr/bin/env python3
"""m2c drafts of PS2 functions: py -3 tools/m2c.py ADDR [ADDR...] [--context FILE]

Asm comes from gt4-decomp's `match.py gnu`, which needs orig/.../CORE.GT4 (extracted from the
disc) and build/functions.csv (normally from splat; here written from the symbol table, source
names and asm_functions.txt, with any requested address added: a function's span runs to the
next known start)."""
import csv, os, re, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DECOMP = ROOT / "third_party" / "gt4-decomp"
M2C = ROOT / "tools" / "dl" / "m2c"
CSV = DECOMP / "build" / "functions.csv"
OUT = ROOT / "build" / "m2c"


def known():
    a = set()
    if CSV.exists():
        a |= {int(r["address"], 16) for r in csv.DictReader(open(CSV))}
    if len(a) < 1000:
        for l in open(DECOMP / "config" / "symbol_addrs.txt"):
            m = re.search(r"=\s*0x([0-9A-Fa-f]+);.*type:func", l)
            if m:
                a.add(int(m.group(1), 16))
        for _, _, fs in os.walk(DECOMP / "src"):
            for f in fs:
                m = re.match(r"func_([0-9A-F]{8})", f)
                if m:
                    a.add(int(m.group(1), 16))
        for l in open(DECOMP / "config" / "asm_functions.txt"):
            if l.strip() and not l.startswith("#"):
                a.add(int(l.split()[0], 16))
    return a


def main():
    args = sys.argv[1:]
    extra = []
    if "--context" in args:
        i = args.index("--context")
        extra = ["--context", str(Path(args[i + 1]).resolve())]
        del args[i:i + 2]
    addrs = [int(x, 16) for x in args]
    a = sorted(known() | set(addrs))
    CSV.parent.mkdir(parents=True, exist_ok=True)
    with open(CSV, "w", newline="\n") as f:
        f.write("address,max_size,calls\n")
        for i, x in enumerate(a[:-1]):
            f.write(f"{x:08x},{a[i + 1] - x},0\n")
    OUT.mkdir(parents=True, exist_ok=True)
    for x in addrs:
        s = OUT / f"{x:08X}.s"
        r = subprocess.run([sys.executable, "tools/match.py", "gnu", f"0x{x:08X}"], cwd=DECOMP, capture_output=True, text=True)
        s.write_text(r.stdout)
        r = subprocess.run([sys.executable, "m2c.py", "--target", "mips-gcc-c", *extra, str(s)], cwd=M2C, capture_output=True, text=True)
        print(f"// ==== 0x{x:08X}\n{r.stdout}{r.stderr}")


main()
