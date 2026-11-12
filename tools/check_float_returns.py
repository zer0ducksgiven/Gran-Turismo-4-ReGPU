#!/usr/bin/env python3
"""Finds declarations that give a function a non-float return type where its definition returns float.

On the EE a float comes back in $f0 and an int in $v0, so a caller that declares `void f()` or
`int f()` for a float function is harmless there. Natively (cdecl, 32-bit) a float result is
pushed on the x87 stack by the callee and popped by a caller that knows it is a float; a caller
that declares anything else never pops it, so every call leaks one of the eight x87 slots. After
eight calls every x87 push is masked into a QNaN (found with GT4_FPE_TRAP: x87-stack-overflow in
func_0057D118 / func_0042D430, which load their float result), and the sources that read it
get NaN. Declarations of an integer return that is a float function's result are rewritten to
float; the callers that used the integer result get a converted value in place of the stale $v0
that the EE code read.

Usage: py -3 tools/check_float_returns.py [--fix]
  --fix  rewrites those declarations' return types to float (build copy and src/game/override).
Only function declarations (`;`) in files other than the definition's are touched."""
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_wide_params import DECL, ROOT, SRC, OVERRIDE, strip_comments  # noqa: E402

FLOAT = re.compile(r"^(?:const\s+)?(float|f32)$")
# void wrappers that `return float_function();` (the result stays on the x87 stack for their own
# callers: a pass-through); rewriting the callee's declaration alone stops them compiling
SKIP_FILES = {"RaceLanBattle__virtual_37.cpp", "func_0036FF10.cpp", "func_003700D0.cpp", "func_00400FA0.cpp", "func_001226C8.cpp",
              "func_0044DFC8.cpp", "func_0044DFE8.cpp"}  # the last two: wrappers of a variadic function that drop its arguments (a crash in func_00493C70 once the stack layout changed)
INT = re.compile(r"^(void|int|s32|u32|s16|u16|s8|u8|char|short|long|unsigned|unsigned int|signed int|unsigned long|unsigned short|unsigned char|bool)$")


def ret_part(prefix):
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
            if re.search(r"[=(,]\s*$|\breturn\b", prefix) or not prefix.strip():
                continue
            ret = ret_part(prefix)
            if not ret or "*" in ret or "(" in ret or "&" in ret or "::" in ret:
                continue
            if body == "{":
                if FLOAT.match(ret):
                    defs[name] = f
            else:
                decls.append((f, name, ret, m.start() - len(prefix), m.start()))
    edits, found = {}, 0
    for f, name, ret, a, b in decls:
        if name not in defs or defs[name] == f or not INT.match(ret) or f.name in SKIP_FILES:
            continue
        found += 1
        print(f"{f.relative_to(ROOT)}: {ret} {name}() vs definition {defs[name].relative_to(ROOT)}: float")
        edits.setdefault(f, []).append((a, b, ret))
    print(f"{found} non-float declarations of float functions")
    if fix:
        for f, es in edits.items():
            raw = f.read_text(errors="replace")
            for a, b, ret in sorted(es, key=lambda e: e[0], reverse=True):
                seg = raw[a:b]
                new = re.sub(r"\b" + re.escape(ret) + r"\b", "float", seg, count=1)
                raw = raw[:a] + new + raw[b:]
            f.write_text(raw)
            dst = OVERRIDE / f.relative_to(SRC)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dst)
        if edits:
            print(f"{len(edits)} files rewritten")


if __name__ == "__main__":
    main()
