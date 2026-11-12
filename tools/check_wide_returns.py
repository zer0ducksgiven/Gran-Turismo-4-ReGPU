#!/usr/bin/env python3
"""Finds declarations whose return type is 32-bit where the definition returns 64 bits.

On the EE a 64-bit integer comes back in one register ($v0), so a caller that declares the result
as int still receives all of it and passes it on whole (func_003BB440 hands func_00447C50's race id,
table index in the high word, straight to func_003BB478). Natively (cdecl) the value comes back in
edx:eax and an int declaration keeps only eax: the id loses its table and the lookup fails.

Usage: py -3 tools/check_wide_returns.py [--fix]
  --fix  rewrites those declarations' return types to long long (unsigned long long for unsigned
         ones), in the build copy and in src/game/override."""
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_wide_params import DECL, ROOT, SRC, OVERRIDE, WIDE, strip_comments  # noqa: E402

NARROW = re.compile(r"\b(unsigned\s+int|unsigned\s+long(?!\s+long)|unsigned|signed\s+int|int|s32|u32|long(?!\s+long))\b")


def ret_part(prefix):
    """The return type words before the name: no storage words, no pointer."""
    return re.sub(r'\bextern\s*(?:"C"\s*)?|\bstatic\b|\binline\b', "", prefix).strip()


def main():
    fix = "--fix" in sys.argv
    defs, decls = {}, []
    for f in SRC.rglob("*"):
        if f.suffix not in (".c", ".cpp"):
            continue
        text = strip_comments(f.read_text(errors="replace"))
        for m in DECL.finditer(text):
            name, body = m.group(1), m.group(4)
            line_start = text.rfind("\n", 0, m.start()) + 1
            prefix = re.split(r"[;{}]", text[line_start:m.start()])[-1]
            if re.search(r"[=(,]\s*$|\breturn\b", prefix):
                continue
            ret = ret_part(prefix)
            if not ret or "*" in ret or "(" in ret:
                continue
            if body == "{":
                defs[name] = (f, ret)
            else:
                decls.append((f, name, ret, m.start() - len(prefix), m.start()))
    found, edits = 0, {}
    for f, name, ret, a, b in decls:
        if name not in defs or defs[name][0] == f:
            continue
        dret = defs[name][1]
        if not WIDE.search(dret) or WIDE.search(ret):
            continue
        n = NARROW.search(ret)
        if not n or NARROW.sub("", ret).strip():
            continue  # a struct or typedef return: leave it
        found += 1
        print(f"{f.relative_to(ROOT)}: {ret} {name}() vs definition {defs[name][0].relative_to(ROOT)}: {dret}")
        if fix:
            wide = "unsigned long long" if n.group(1).startswith("unsigned") or n.group(1) == "u32" else "long long"
            edits.setdefault(f, []).append((a, b, wide, n))
    print(f"{found} narrow declarations of 64-bit returns")
    # a 32-bit local that takes the result whole: `int v0 = func_00447C50(arg1);`
    wide_names = [n for n, (_, r) in defs.items() if WIDE.search(r)]
    if wide_names:
        local = re.compile(r"(?<![\w*])(int|s32|u32|unsigned int|unsigned)(\s+\w+\s*=\s*(?:" + "|".join(map(re.escape, wide_names)) + r")\s*\()")
        nl = 0
        for f in SRC.rglob("*"):
            if f.suffix not in (".c", ".cpp"):
                continue
            raw = f.read_text(errors="replace")
            new, k = local.subn(lambda m: ("unsigned long long" if m.group(1).startswith("u") else "long long") + m.group(2), raw)
            if not k:
                continue
            nl += k
            print(f"{f.relative_to(ROOT)}: {k} narrow locals")
            if fix:
                f.write_text(new)
                dst = OVERRIDE / f.relative_to(SRC)
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(f, dst)
        print(f"{nl} narrow locals of 64-bit returns")
    for f, es in edits.items():
        raw = f.read_text(errors="replace")
        for a, b, wide, n in sorted(es, key=lambda e: e[0], reverse=True):
            seg = raw[a:b]
            seg = NARROW.sub(wide, seg, count=1)
            raw = raw[:a] + seg + raw[b:]
        f.write_text(raw)
        dst = OVERRIDE / f.relative_to(SRC)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(f, dst)
    if edits:
        print(f"{len(edits)} files rewritten")


if __name__ == "__main__":
    main()
