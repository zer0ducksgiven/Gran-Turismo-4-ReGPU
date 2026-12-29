#!/usr/bin/env python3
"""Native address(es) -> function, from the linker map of the last build (build/Release/gt4pc.map, on Linux build/linux/gt4pc.map).

Usage: py -3 tools/addr2func.py 6001A2B4 [more addresses]   (or pipe a crash log line in)
"""
import bisect
import re
import sys
from pathlib import Path

BUILD = Path(__file__).resolve().parent.parent / "build"
MAP = max((BUILD / d / "gt4pc.map" for d in ("Release", "linux")), key=lambda p: p.stat().st_mtime if p.is_file() else 0)


def load():
    syms = []
    for line in MAP.read_text(errors="replace").splitlines():
        # " 0001:00001234       _func_00123456             60002234 f   obj.o"
        m = re.match(r"\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+(?:00000000)?([0-9a-fA-F]{8})\s", line)  # lld writes 16 digits
        if m:
            syms.append((int(m.group(2), 16), m.group(1)))
    syms.sort()
    return syms


def main():
    syms = load()
    keys = [a for a, _ in syms]
    text = " ".join(sys.argv[1:]) if len(sys.argv) > 1 else sys.stdin.read()
    for tok in re.findall(r"\b(?:0x)?(6[0-3][0-9A-Fa-f]{6})\b", text):
        a = int(tok, 16)
        i = bisect.bisect_right(keys, a) - 1
        print(f"{a:08X}  {syms[i][1]}+0x{a - syms[i][0]:X}" if i >= 0 else f"{a:08X}  ?")


if __name__ == "__main__":
    main()
