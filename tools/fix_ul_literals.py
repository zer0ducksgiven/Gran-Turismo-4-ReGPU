#!/usr/bin/env python3
"""Widens `unsigned long` integer literals (`1UL`, `0x1c0UL`) in game sources to `ULL`.

On the EE `long` is 64 bits, and the decompiled GS-register code builds 64-bit masks from them
(`Q(0x1c0) & ~(1UL << 34)`, `Q(0x1b8) & ~0x1c0UL`). On i686 `long` is 32 bits: the shift is
undefined and `~0x1c0UL` zero-extends, clearing the register's upper half. A signed `L` literal is
widened only where it is shifted by 32 or more (headers use `1L`, `199009L` harmlessly).

Usage: py -3 tools/fix_ul_literals.py   (edits the build copy and mirrors it into src/game/override)"""
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
UL = re.compile(r"\b(0[xX][0-9a-fA-F]+|[0-9]+)(?:[uU][lL]|[lL][uU])\b")
L_WIDE = re.compile(r"\b(0[xX][0-9a-fA-F]+|[0-9]+)[lL]\b(\s*<<\s*(?:3[2-9]|[4-6][0-9])\b)")


def main():
    changed = 0
    for f in sorted(SRC.rglob("*")):
        if f.suffix not in (".c", ".cpp"):
            continue
        text = f.read_text(errors="replace")
        new = UL.sub(r"\1ULL", text)
        new = L_WIDE.sub(r"\1LL\2", new)
        if new == text:
            continue
        f.write_text(new)
        dst = OVERRIDE / f.relative_to(SRC)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(f, dst)
        changed += 1
    print(f"{changed} files rewritten")


if __name__ == "__main__":
    main()
