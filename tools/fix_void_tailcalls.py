#!/usr/bin/env python3
"""Wrappers the decomp wrote as void that hand back their callee's result.

gcc 2.96 compiles `return g(x);` in a one-call wrapper to a call whose $v0 is left as it is up to
`jr $ra`, and the decomp often writes `void f(x) { g(x); }`. On the PS2 the caller still found
g's result in $v0; natively a void function leaves eax as whatever, and a caller that declares f
as returning a pointer reads garbage (func_00447D78, the course name: strcat on NULL).

A definition qualifies when its body is a single call statement to a function whose definition
returns a value, the MIPS at the definition's address ends that call with `jr $ra` and no write of
$v0 after it, and some other file declares the wrapper with a non-void return. The wrapper then
returns the callee's type and value.

Usage: py -3 tools/fix_void_tailcalls.py [--fix]"""
import re
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_wide_params import DECL, ROOT, SRC, OVERRIDE, strip_comments  # noqa: E402

RAM = (ROOT / "build" / "core" / "ram.bin").read_bytes()
SYMS = {}
for line in (ROOT / "third_party" / "gt4-decomp" / "config" / "symbol_addrs.txt").read_text(errors="replace").splitlines():
    m = re.match(r"\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)", line)
    if m:
        SYMS[m.group(1)] = int(m.group(2), 16)


NORM = {"s32": "int", "int": "int", "u32": "unsigned int", "unsigned int": "unsigned int", "s64": "long long",
        "u64": "unsigned long long", "long long": "long long", "unsigned long long": "unsigned long long",
        "float": "float", "f32": "float", "char *": "char *", "const char *": "const char *", "void *": "void *"}


def addr_of(name):
    m = re.fullmatch(r"func_([0-9A-F]{8})", name)
    return int(m.group(1), 16) if m else SYMS.get(name)


def word(a):
    return struct.unpack_from("<I", RAM, a)[0]


def tail_keeps_v0(a):
    """The function's last jal is followed (after its delay slot) only by restores and jr $ra,
    none of which writes $v0 / $v1."""
    end = None
    for i in range(a, a + 0x400, 4):
        if word(i) == 0x03E00008:
            end = i
            break
    if end is None:
        return False
    last_jal = None
    for i in range(a, end, 4):
        if word(i) >> 26 == 3:
            last_jal = i
    if last_jal is None:
        return False
    for i in range(last_jal + 8, end + 8, 4):
        w = word(i)
        op = w >> 26
        rt, rd = (w >> 16) & 31, (w >> 11) & 31
        dest = rd if op == 0 else rt
        if op in (0x2B, 0x3F, 0x29, 0x28, 0x2F):  # stores write no register
            continue
        if dest in (2, 3) and w != 0:
            return False
    return True


def main():
    fix = "--fix" in sys.argv
    defs, nonvoid_decl = {}, set()
    texts = {}
    for f in SRC.rglob("*"):
        if f.suffix not in (".c", ".cpp"):
            continue
        raw = f.read_text(errors="replace")
        text = strip_comments(raw)
        texts[f] = raw
        for m in DECL.finditer(text):
            name = m.group(1)
            line_start = text.rfind("\n", 0, m.start()) + 1
            prefix = re.split(r"[;{}]", text[line_start:m.start()])[-1]
            if re.search(r"[=(,]\s*$|\breturn\b", prefix):
                continue
            ret = re.sub(r'\bextern\s*(?:"C"\s*)?|\bstatic\b|\binline\b', "", prefix).strip()
            if not ret:
                continue
            if m.group(4) == "{":
                defs[name] = (f, ret, m)
            elif ret != "void":
                nonvoid_decl.add((name, f))
    found = 0
    for name, (f, ret, m) in sorted(defs.items()):
        if ret != "void" or not any(n == name and g != f for n, g in nonvoid_decl):
            continue
        raw = texts[f]
        text = strip_comments(raw)
        open_at = m.end() - 1
        close = text.find("}", open_at)
        body = text[open_at + 1:close].strip()
        bm = re.fullmatch(r"(\w+)\s*\(([^;]*)\)\s*;", body)
        if not bm or bm.group(1) not in defs:
            continue
        callee_ret = defs[bm.group(1)][1]
        if callee_ret == "void":
            continue
        a = addr_of(name)
        if a is None or not tail_keeps_v0(a):
            continue
        found += 1
        print(f"{f.relative_to(ROOT)}: void {name} -> {callee_ret} (returns {bm.group(1)})")
        if fix:
            # plain C spelling: the callee's typedefs and structs may not exist in this file
            t = NORM.get(re.sub(r"\s+", " ", callee_ret), "void *" if "*" in callee_ret else "int")
            cast = "(void *)" if t == "void *" else ""
            ls = text.rfind("\n", 0, m.start()) + 1
            head = raw[ls:m.start()]
            new_head = re.sub(r"\bvoid\b\s*", t + " ", head, count=1)
            new_body = raw[open_at + 1:close].replace(bm.group(1) + "(", "return " + cast + bm.group(1) + "(", 1)
            raw = raw[:ls] + new_head + raw[m.start():open_at + 1] + new_body + raw[close:]
            # this file's own prototype of the callee says void too
            raw = re.sub(r"\bvoid(\s+)" + bm.group(1) + r"\s*\(", t + r"\1" + bm.group(1) + "(", raw, count=1)
            f.write_text(raw)
            dst = OVERRIDE / f.relative_to(SRC)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dst)
    print(f"{found} void wrappers that return their callee's result")


if __name__ == "__main__":
    main()
