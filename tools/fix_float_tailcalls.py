#!/usr/bin/env python3
"""Void functions the decomp wrote as `g(); return;` where the MIPS tail-jumps to a float function.

On the EE a function that ends with `j g` (or `jal g; jr $ra`) leaves g's result in $f0 for its own
caller. The decomp declares such wrappers `void`, so natively the float g returns on the x87 stack is
popped and dropped, and a caller that reads the wrapper's float (func_0042D688 stores func_0042DAA0's
result) gets whatever the x87 / SSE register held: a QNaN at race load that ends up in the car and
camera matrices (found with GT4_WATCH on VU0 vf28 -> func_00487... func_0057D8A0 sincos input).

A void definition qualifies when the MIPS at its address contains an exit `j T` (T outside the
function) whose target definition returns float, or its only call is `jal T; jr $ra` with no $f0
write after it. Its tail call statements to float-returning callees become `return g(..);` and the
function returns float. Repeats until nothing changes (a wrapper of a wrapper).

Usage: py -3 tools/fix_float_tailcalls.py [--fix]   (rewrites build/game/src and src/game/override)"""
import re
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_wide_params import DECL, ROOT, SRC, OVERRIDE, strip_comments  # noqa: E402

RAM = (ROOT / "build" / "core" / "ram.bin").read_bytes()
FLOAT = ("float", "f32")


SYM = {}
for _l in (ROOT / "third_party" / "gt4-decomp" / "config" / "symbol_addrs.txt").read_text(errors="replace").splitlines():
    _m = re.match(r"(\w+)\s*=\s*0x([0-9A-Fa-f]+);\s*//\s*type:func", _l)
    if _m:
        SYM.setdefault(int(_m.group(2), 16), []).append(_m.group(1))


SYMREV = {n: a for a, ns in SYM.items() for n in ns}


def names_at(t):
    return ["func_%08X" % t] + SYM.get(t, [])


def word(a):
    return struct.unpack_from("<I", RAM, a)[0]


def sx(v, b):
    return v - (1 << b) if v & (1 << (b - 1)) else v


def exits(a):
    """Targets of tail jumps (`j T` leaving the function) and whether the last call is a jal+jr tail."""
    maxt, i, out = a, a, []
    while i < a + 0x1000:
        w = word(i)
        op = w >> 26
        if op in (1, 4, 5, 6, 7, 0x14, 0x15, 0x16, 0x17):
            maxt = max(maxt, i + 4 + (sx(w & 0xFFFF, 16) << 2))
        if op == 2:
            t = (w & 0x3FFFFFF) << 2
            if not (a <= t < max(maxt, i + 8)) :
                out.append(t)
            if i + 8 > maxt:
                break
        elif w == 0x03E00008 and i + 8 > maxt:
            break
        i += 4
    return out


def main():
    fix = "--fix" in sys.argv
    files = {}
    for f in SRC.rglob("*"):
        if f.suffix in (".c", ".cpp"):
            files[f] = f.read_text(errors="replace")
    total = 0
    for _ in range(8):
        defs, fl = {}, set()
        for f, raw in files.items():
            text = strip_comments(raw)
            for m in DECL.finditer(text):
                if m.group(4) != "{":
                    continue
                ls = text.rfind("\n", 0, m.start()) + 1
                prefix = re.split(r"[;{}]", text[ls:m.start()])[-1]
                if re.search(r"[=(,]\s*$|\breturn\b", prefix):
                    continue
                ret = re.sub(r'\bextern\s*(?:"C"\s*)?|\bstatic\b|\binline\b', "", prefix).strip()
                if m.group(1) not in defs or ret in FLOAT:
                    defs[m.group(1)] = (f, ret, m)
                if ret in FLOAT:
                    fl.add(m.group(1))
        changed = 0
        for name, (f, ret, m) in sorted(defs.items()):
            fm = re.fullmatch(r"func_([0-9A-F]{8})", name)
            if ret not in ("void", "s32", "int", "u32") or name in ("func_0044DFC8", "func_0044DFE8"):  # these two wrap a variadic function (see check_float_returns.py SKIP_FILES)
                continue
            if fm:
                a = int(fm.group(1), 16)
            elif name in SYMREV:  # a named function (decomp symbol_addrs.txt)
                a = SYMREV[name]
            else:
                continue
            tgt = [t for t in exits(a) if any(n in fl for n in names_at(t))]
            if not tgt:
                continue
            raw = files[f]
            text = strip_comments(raw)
            open_at = m.end() - 1
            depth, k = 0, open_at
            while True:
                depth += (text[k] == "{") - (text[k] == "}")
                if depth == 0:
                    break
                k += 1
            body = raw[open_at + 1:k]
            callees = {n for t in tgt for n in names_at(t)}
            # tail statement: `g(...);` followed by `return;` or by the end of the body
            nb = re.sub(r"(?<![\w.>])((?:func_[0-9A-F]{8}|\w+__\w+))\s*(\((?:[^;{}]|\([^()]*\))*\)\s*;)(\s*)(?:return\s*;)?(?=\s*(?:\}|$|return\s*;)|\s*$)",
                        lambda mm: ("return " + mm.group(1) + mm.group(2) + mm.group(3)) if (mm.group(1) in callees or mm.group(1) in fl) else mm.group(0), body)
            nb = re.sub(r"return\s+return", "return", nb)
            has_ret = re.search(r"\breturn\s+(?:" + "|".join(map(re.escape, sorted(callees | fl & {n for t in tgt for n in names_at(t)}))) + r")\s*\(", nb)
            if nb == body and (ret == "void" or not has_ret):
                print(f"{f.relative_to(SRC)}: {name}: MIPS tail-jumps to float {sorted(callees)} but no matching C tail statement")
                continue
            raw = raw[:open_at + 1] + nb + raw[k:]
            # the definition's return type, and any local prototype of this function, become float
            raw = re.sub(r"\b(?:void|s32|int|u32)(\s+)" + name + r"\s*\(", lambda mm: "float" + mm.group(1) + name + "(", raw)
            for c in callees:
                raw = re.sub(r"\b(?:s32|int|void)(\s+)(" + c + r"(?:__gt4ford)?\s*\()", r"float\1\2", raw)
                raw = re.sub(r"\bstatic inline (?:s32|int|void)(\s+" + c + r"\s*\()", r"static inline float\1", raw)
            raw = re.sub(r"return\s+return", "return", raw)
            files[f] = raw
            changed += 1
            print(f"{f.relative_to(SRC)}: {ret} {name} -> float (tail-jumps to {sorted(callees)})")
        total += changed
        if not changed:
            break
    print(f"{total} void wrappers made float")
    if fix:
        for f, raw in files.items():
            if f.read_text(errors="replace") != raw:
                f.write_text(raw)
                dst = OVERRIDE / f.relative_to(SRC)
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(f, dst)


if __name__ == "__main__":
    main()
