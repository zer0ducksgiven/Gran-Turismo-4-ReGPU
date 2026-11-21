#!/usr/bin/env python3
"""Finds declarations that give a function a float return type where its definition returns an
integer or void (the reverse of tools/check_float_returns.py).

On the EE an int comes back in $v0 and a float in $f0, so a mismatched prototype costs nothing
there. Natively a caller that declares `float f()` pops the x87 stack after the call; when f is
really an int (or void) function nothing was pushed, so the pop takes an empty register: the
value is the x87 "indefinite" QNaN (0xFFC00000) and the stack depth is off by one from then on,
which turns a later push into a NaN as well (GT4_FPE_TRAP: x87-stack-underflow at `fstp st(0)`
right after such a call, e.g. func_00427DA8 -> func_0042C300 -> func_0042B440).

Each definition is checked against the MIPS (build/core/ram.bin) so a wrong definition is not
taken on trust: the return is "int" when the instructions before each `jr ra` write $v0 and not
$f0, "float" for the reverse, and a tail jump (`j T`) takes T's definition. Only "int" results
are fixed.

Usage: py -3 tools/check_int_returns.py [--fix]
  --fix  rewrites those declarations' return types to the definition's (build copy and
         src/game/override); declarations in a file that also uses the result as a float in an
         expression are left alone and listed."""
import re
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_wide_params import DECL, ROOT, SRC, OVERRIDE, strip_comments  # noqa: E402
from check_float_returns import FLOAT, INT, ret_part  # noqa: E402

RAM = (ROOT / "build" / "core" / "ram.bin").read_bytes()
SYMS = {}
for line in (ROOT / "third_party" / "gt4-decomp" / "config" / "symbol_addrs.txt").read_text(errors="replace").splitlines():
    m = re.match(r"\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)", line)
    if m:
        SYMS[m.group(1)] = int(m.group(2), 16)


def addr_of(name):
    m = re.fullmatch(r"func_([0-9A-F]{8})", name)
    return int(m.group(1), 16) if m else SYMS.get(name)


def word(a):
    return struct.unpack_from("<I", RAM, a)[0] if 0 <= a < len(RAM) - 4 else 0


def writes(w):
    """('v0'|'f0'|None) written by the instruction word w."""
    op = w >> 26
    rt, rd = (w >> 16) & 31, (w >> 11) & 31
    if op == 0x11:  # COP1
        fmt = (w >> 21) & 31
        if fmt in (0x10, 0x14) and ((w >> 6) & 31) == 0:  # S/W fmt, fd = f0
            return "f0"
        if fmt == 0x04 and ((w >> 11) & 31) == 0:  # mtc1 rt, $f0
            return "f0"
        if fmt == 0x00 and rt == 2:  # mfc1 $v0
            return "v0"
        return None
    if op == 0x31 and rt == 0:  # lwc1 $f0
        return "f0"
    if op == 0 and rd == 2 and (w & 0x3F) not in (0x08, 0x09):  # SPECIAL with rd = v0
        return "v0"
    if op in (0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x18, 0x19, 0x20, 0x21, 0x23, 0x24, 0x25, 0x37) and rt == 2:
        return "v0"
    return None


def mips_return(a, depth=0):
    """'int', 'float' or None for the function at a."""
    if a is None or depth > 4:
        return None
    seen = set()
    for p in range(a, a + 0x8000, 4):
        w = word(p)
        if w == 0x03E00008:  # jr ra: look back from its delay slot
            for q in range(p + 4, max(a, p - 48) - 4, -4):
                r = writes(word(q))
                if r:
                    seen.add(r)
                    break
            # a leaf function ends here; keep scanning for other exits only within it
            if word(p + 8) == 0 or p - a > 0x4000:
                break
        elif (w >> 26) == 0x02 and depth < 4:  # j target: a tail call
            t = ((p + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            if not (a <= t < p + 0x100):
                r = mips_return(t, depth + 1)
                if r:
                    seen.add("v0" if r == "int" else "f0")
                break
        if p > a and w == 0x27BDFFF0 and False:
            break
    if seen == {"v0"}:
        return "int"
    if seen == {"f0"}:
        return "float"
    return None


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
                if INT.match(ret):
                    defs[name] = (f, ret)
            elif FLOAT.match(ret):
                decls.append((f, name, ret, m.start() - len(prefix), m.start()))
    # functions that exist only as recompiled code (no C definition): the recompiler's return kind
    for f in (ROOT / "src" / "game" / "runtime").glob("recomp_gen*.c"):
        for m in re.finditer(r'^(int|void|float|double) gr_\w+\([^)]*\) __asm__\("_(func_[0-9A-F]{8})"\)', f.read_text(errors="replace"), re.M):
            if m.group(1) in ("int", "void") and m.group(2) not in defs:
                defs[m.group(2)] = (f, m.group(1))
    edits, found, skipped = {}, 0, 0
    for f, name, ret, a, b in decls:
        if name not in defs or defs[name][0] == f:
            continue
        mr = mips_return(addr_of(name))
        dret = defs[name][1]
        tag = {"int": "MIPS int", "float": "MIPS float (definition wrong?)", None: "MIPS unclear"}[mr]
        print(f"{f.relative_to(ROOT)}: {ret} {name}() vs definition {defs[name][0].relative_to(ROOT)}: {dret}  [{tag}]")
        found += 1
        if mr != "int":
            skipped += 1
            continue
        edits.setdefault(f, []).append((a, b, ret, "int" if dret == "void" else dret))
    print(f"{found} float declarations of int/void functions, {found - skipped} confirmed int by the MIPS")
    if fix:
        for f, es in edits.items():
            raw = f.read_text(errors="replace")
            for a, b, ret, new_ret in sorted(es, key=lambda e: e[0], reverse=True):
                seg = raw[a:b]
                raw = raw[:a] + re.sub(r"\b" + re.escape(ret) + r"\b", new_ret, seg, count=1) + raw[b:]
            f.write_text(raw)
            dst = OVERRIDE / f.relative_to(SRC)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dst)
        if edits:
            print(f"{len(edits)} files rewritten")


if __name__ == "__main__":
    main()
