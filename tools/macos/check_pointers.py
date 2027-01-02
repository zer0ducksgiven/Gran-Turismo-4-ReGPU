#!/usr/bin/env python3
"""Do game code and the host agree on which arguments are addresses? For the Mac, run on the PC by build_wsl.sh.

On Windows a game address is a host address, so game code may declare a host function's `const char*` as `s32` and
nobody notices. On the Mac the address step (guestptr) makes a host address of every pointer it sees, and of no integer:
such a call hands the host a game address, and the host crashes on it."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NAMES = set((ROOT / "tools/macos/host_syms.txt").read_text().split())


def files(*where):
    out = subprocess.run(["git", "ls-files", "--", *where], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split("\n")
    return [ROOT / f for f in out if f.endswith((".c", ".cpp", ".h", ".inl"))]


def split(args):
    parts, deep, now = [], 0, ""
    for c in args:
        deep += (c in "(<") - (c in ")>")
        if c == "," and not deep:
            parts.append(now)
            now = ""
        else:
            now += c
    return [p.strip() for p in parts + [now] if p.strip() and p.strip() != "void"]


POINTER = re.compile(r"[*&\[]|\b(LPCSTR|LPSTR|HANDLE|GsTarget)\b")
ROW = re.compile(r"(?:^|[;{}\n])[ \t]*((?:extern\s+(?:\"C\"\s*)?)?(?:[A-Za-z_][\w:]*[\s*&]+)+?)(?:GT4_GAME_ABI\s+)?(gt4\w+)\s*\(((?:[^()]|\([^()]*\))*)\)\s*(?=[;{,])")


def shapes(paths):
    """name -> {(result is an address, each argument is one): where}"""
    got = {}
    for p in paths:
        text = p.read_text(encoding="utf-8", errors="replace")
        if "gt4" not in text:
            continue
        text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
        text = re.sub(r"//[^\n]*", "", text)
        for m in ROW.finditer(text):
            kind, name, args = m.group(1), m.group(2), m.group(3)
            if name not in NAMES or re.match(r"\s*(return|else|case|goto)\b", kind):
                continue
            shape = (bool(POINTER.search(kind)),) + tuple(bool(POINTER.search(a)) for a in split(args))
            got.setdefault(name, {}).setdefault(shape, p.relative_to(ROOT).as_posix())
    return got


def main():
    host, game = shapes(files("src/hal", "src/host", "src/platform/macos", "src/native")), shapes(files("src/game"))
    bad = 0
    for name in sorted(game):
        real = host.get(name)
        if not real:
            continue
        for shape, where in game[name].items():
            if shape not in real and not any(len(r) != len(shape) for r in real):
                bad += 1
                print(f"{name}: {where} {shape} but {next(iter(real.values()))} {next(iter(real))}")
    print(f"check_pointers: {len(game)} host functions called, {bad} declared with a number for an address or the other way round")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
