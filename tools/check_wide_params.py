#!/usr/bin/env python3
"""Finds declarations whose 64-bit parameters disagree with the definition.

On the EE a 64-bit integer (long long, s64, u64) fits in one argument register, so a caller that
declares the parameter as int and a callee that defines it as long long agree there. Natively
(cdecl, 32-bit) the 64-bit parameter takes two stack slots, so every later argument shifts by one
and the callee reads garbage. This tool reads each definition with a 64-bit parameter and reports
declarations of the same function, in other files, that give that position a 32-bit type (or a
32-bit position a 64-bit type).

Usage: py -3 tools/check_wide_params.py [--fix]
  --fix  rewrites those declarations' parameter types to the definition's (build copy and
         src/game/override), when the parameter counts match."""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
WIDE = re.compile(r"\b(long\s+long|s64|u64|__int64|int64_t|uint64_t)\b")
DECL = re.compile(r"\b(func_[0-9A-F]{8}|\w+__\w+)\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)\s*(throw\s*\(\s*\))?\s*([;{])")


def split(p):
    out, depth, cur = [], 0, ""
    for ch in p:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return [] if out in ([], ["void"]) else out


def is_wide(p):
    return bool(WIDE.search(p.split("=")[0])) and "*" not in p


def strip_comments(s):
    return re.sub(r"/\*.*?\*/|//[^\n]*", lambda m: " " * len(m.group(0)), s, flags=re.S)


def main():
    fix = "--fix" in sys.argv
    defs, decls = {}, []
    for f in SRC.rglob("*"):
        if f.suffix not in (".c", ".cpp"):
            continue
        text = strip_comments(f.read_text(errors="replace"))
        for m in DECL.finditer(text):
            name, params, body = m.group(1), split(m.group(2)), m.group(4)
            line_start = text.rfind("\n", 0, m.start()) + 1
            prefix = re.split(r"[;{}]", text[line_start:m.start()])[-1]
            if body == "{":
                if re.search(r"[=(,]\s*$|\breturn\b", prefix) is None:
                    defs[name] = (f, params)
            elif re.search(r"\b(extern|void|int|char|s32|u32|s64|u64|long|unsigned|short|float|double|struct|\w+\s*\*)\b", prefix) and not re.search(r"[=(,]\s*$|\breturn\b", prefix):
                decls.append((f, name, params, m.start(2), m.end(2)))
    found = 0
    edits = {}
    for f, name, params, a, b in decls:
        if name not in defs or defs[name][0] == f:
            continue
        dparams = defs[name][1]
        bad = [i for i in range(min(len(params), len(dparams))) if is_wide(dparams[i]) != is_wide(params[i])]
        # a declaration shorter than the definition, past a wide parameter, still shifts nothing it passes
        if not bad:
            continue
        found += 1
        print(f"{f.relative_to(ROOT)}: {name}({', '.join(params)}) vs definition {defs[name][0].relative_to(ROOT)}: ({', '.join(dparams)})")
        if fix and len(params) <= len(dparams):
            new = []
            for i, p in enumerate(params):
                if i in bad:
                    t = re.sub(r"\s*\b\w+\s*(=.*)?$", "", dparams[i].split("=")[0]).strip() if len(dparams[i].split()) > 1 else dparams[i]
                    new.append(t or dparams[i])
                else:
                    new.append(p)
            edits.setdefault(f, []).append((a, b, ", ".join(new)))
    print(f"{found} mismatched declarations")
    for f, es in edits.items():
        text = f.read_text(errors="replace")
        for a, b, s in sorted(es, reverse=True):
            text = text[:a] + s + text[b:]
        f.write_text(text)
        dst = OVERRIDE / f.relative_to(SRC)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(f, dst)
    if edits:
        print(f"{len(edits)} files rewritten")


if __name__ == "__main__":
    main()
