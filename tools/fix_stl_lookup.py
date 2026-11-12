#!/usr/bin/env python3
"""One-off repair: SGI STL (gcc 2.96 era) uses members of dependent base classes unqualified
(`_M_node` in list<T>, inherited from _List_base<T>), which standard two-phase lookup rejects.
Compile the failing sources, insert `this->` at each exact position clang reports, repeat until
clean, and write the patched headers to src/game/include/stl/ as port overrides.

Usage: py -3 tools/fix_stl_lookup.py   (then re-run tools/port_import.py and port_build.py)
"""
import json
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAME = ROOT / "build" / "game"
sys.path.insert(0, str(ROOT / "tools"))
import port_build  # noqa: E402  (flags)

ERR = re.compile(r"([^\s:]+\.h):(\d+):(\d+): error: (?:use of undeclared identifier|explicit qualification required to use member) '(_M_\w+)'")
OUT = ROOT / "src" / "game" / "include" / "stl"


def main():
    triage = json.loads((GAME / "triage.json").read_text())
    files = sorted(k for k, v in triage["failures"].items() if re.search(r"'_M_\w+'", v.get("error", "")))
    # One representative per distinct (identifier) keeps each pass quick; all of them are re-checked at the end.
    print(f"{len(files)} sources fail on STL dependent-base lookup")
    flags = [*port_build.COMMON, *port_build.CXX_FLAGS]
    flags = [f for f in flags if f not in ("-c",)] + ["-fsyntax-only", "-ferror-limit=0"]
    total = 0
    for round_ in range(20):
        fixes = defaultdict(set)
        for rel in files:
            r = subprocess.run([str(port_build.CLANG), *flags, str(GAME / "src" / rel)], capture_output=True, text=True, errors="replace",
                               cwd=GAME / "src")
            for m in ERR.finditer(r.stderr):
                path = Path(m.group(1))
                if not path.is_absolute():
                    path = (GAME / "src" / path).resolve()
                fixes[path].add((int(m.group(2)), int(m.group(3)), m.group(4)))
        if not fixes:
            break
        for path, spots in fixes.items():
            lines = path.read_text(encoding="utf-8").split("\n")
            # Right to left within a line, so earlier columns stay valid.
            for line, col, ident in sorted(spots, key=lambda s: (s[0], -s[1])):
                text = lines[line - 1]
                if text[col - 1:col - 1 + len(ident)] != ident:
                    sys.exit(f"{path}:{line}:{col}: expected {ident}")
                lines[line - 1] = text[:col - 1] + "this->" + text[col - 1:]
                total += 1
            path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
            rel = path.relative_to(GAME / "include").as_posix()
            dest = ROOT / "src" / "game" / "include" / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            note = "/* GT4 port: copy of gt4-decomp include/{0} with `this->` added where two-phase lookup needs it\n   (tools/fix_stl_lookup.py). */\n".format(rel)
            body = "\n".join(lines)
            dest.write_text(body if body.startswith("/* GT4 port") else note + body, encoding="utf-8", newline="\n")
        print(f"round {round_ + 1}: {sum(len(s) for s in fixes.values())} spots in {', '.join(p.name for p in fixes)}")
    print(f"done: {total} `this->` inserted")


if __name__ == "__main__":
    main()
