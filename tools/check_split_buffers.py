#!/usr/bin/env python3
"""Finds stack buffers the decomp split into consecutive pieces.

m2c names each 16-byte stack slot it sees separately (buf0, buf1, ... or sp10, sp20, ...), so one
buffer that a callee fills whole comes out as several small arrays with only the first one passed
on. The EE frame keeps them contiguous; a native compiler may reorder or pad them, and the callee
then writes past the first piece into whatever lies next to it (saved registers, the return
address). Reports runs of two or more consecutive array declarations of one element type whose
names differ only in a trailing number, where a used piece is followed by pieces that are never
used (those are the rest of its buffer).

Usage: py -3 tools/check_split_buffers.py [--fix]
  --fix  merges each run into one array the size of the run (named after its first piece), in
         the build copy and src/game/override."""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
DECL = re.compile(r"^([ \t]+)((?:unsigned\s+|signed\s+)?\w+)\s+(\w*?)(\d+)\s*\[\s*(\w+)\s*\]\s*;[^\n]*\n", re.M)
SIZES = {"char": 1, "s8": 1, "u8": 1, "short": 2, "s16": 2, "u16": 2, "int": 4, "s32": 4, "u32": 4,
         "long": 4, "float": 4, "f32": 4, "long long": 8, "s64": 8, "u64": 8}


def runs(text):
    ms = list(DECL.finditer(text))
    i = 0
    while i < len(ms):
        j = i
        while (j + 1 < len(ms) and ms[j + 1].start() == ms[j].end() and ms[j + 1].group(2) == ms[i].group(2)
               and ms[j + 1].group(3) == ms[i].group(3) and int(ms[j + 1].group(4)) == int(ms[j].group(4)) + 1
               and ms[j + 1].group(5) == ms[i].group(5)):
            j += 1
        if j > i:
            yield ms[i:j + 1]
        i = j + 1


def main():
    fix = "--fix" in sys.argv
    found = changed = 0
    for f in sorted(SRC.rglob("*")):
        if f.suffix not in (".c", ".cpp"):
            continue
        text = f.read_text(errors="replace")
        edits = []
        for run in runs(text):
            body = text[run[-1].end():]
            used = [bool(re.search(r"\b%s\b" % re.escape(m.group(3) + m.group(4)), body)) for m in run]
            # each used piece takes the unused pieces that follow it (the rest of its buffer, or
            # padding: either way they lie right after it in the EE frame)
            i = 0
            while i < len(run):
                j = i + 1
                while j < len(run) and not used[j]:
                    j += 1
                if used[i] and j - i > 1:
                    seg = run[i:j]
                    names = [m.group(3) + m.group(4) for m in seg]
                    found += 1
                    m0 = seg[0]
                    print(f"{f.relative_to(ROOT)}: {', '.join(names)} ({m0.group(2)} [{m0.group(5)}] each)")
                    if fix:
                        n = f"{m0.group(5)} * {len(seg)}"
                        edits.append((m0.start(), seg[-1].end(),
                                      f"{m0.group(1)}{m0.group(2)} {names[0]}[{n}]; /* one buffer: the decomp split it into {len(seg)} pieces */\n"))
                i = j
        if edits:
            for a, b, s in reversed(edits):
                text = text[:a] + s + text[b:]
            f.write_text(text)
            dst = OVERRIDE / f.relative_to(SRC)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dst)
            changed += 1
    print(f"{found} split buffers" + (f", {changed} files fixed" if fix else ""))


if __name__ == "__main__":
    main()
