#!/usr/bin/env python3
"""Rewrites game sources that access the IPU's registers or FIFOs directly so they call the host's
accessors (src/hal/ipu.cpp) instead of going through the access trap: the IPU registers and
FIFOs, DMA channels 3/4 (fromIPU/toIPU) and the DMAC control registers (D_CTRL, D_STAT, ...).

The IPU pages are mapped no-access and every load or store to them is emulated by an exception
handler: correct, but an exception round trip each, and libmpeg polls the IPU dozens of times per
macroblock. This turns
    *(volatile T *)0x10002010 = expr;     ->  gt4_ipu_wr(0x10002010, expr);
    *(volatile T *)0x10002010             ->  gt4_ipu_rd(0x10002010)      (any other use)
    *(volatile u64 *)0x10002000           ->  gt4_ipu_rd64(0x10002000)
also through a `#define NAME 0x1000xxxx` used as `*(volatile T *)NAME`. Anything else (compound
assignments, pointer variables) is reported and keeps using the trap.

Usage: py -3 tools/fix_ipu_access.py   (edits the build copy and src/game/override, or the
src/game/runtime file in place)"""
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
RUNTIME = ROOT / "src" / "game" / "runtime"
ADDR = r"0x1000(?:2000|2004|2010|2020|2030|2034|7000|7004|7008|700C|7010|7014|7018|701C|B000|B010|B020|B030|B400|B410|B420|B430|E000|E010|E020|E030)"
DECLS = ('#ifdef __cplusplus\nextern "C" {\n#endif\n'
         "unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);\n"
         "unsigned long long gt4_ipu_rd64(unsigned int);\n"
         "#ifdef __cplusplus\n}\n#endif\n")


def transform(text):
    # macros naming an IPU address: substitute the literal so one pattern covers both
    for name, addr in re.findall(r"#define\s+(\w+)\s+\(?(%s)[uU]?\)?\s*\n" % ADDR, text, re.I):
        text = re.sub(r"\(\s*volatile\s+([\w ]+?)\s*\*\s*\)\s*(?:\(%s\)|%s)" % (re.escape(name), re.escape(name)), r"(volatile \1 *)%s" % addr, text)
    access = r"\*\s*\(\s*volatile\s+([\w ]+?)\s*\*\s*\)\s*(\((?:%s)[uU]?\)|(?:%s)[uU]?)" % (ADDR, ADDR)
    # stores: the access, '=', the value up to the end of the statement
    def store(m):
        if re.search(r"128|TI|qword", m.group(1)):  # a whole FIFO qword
            return "gt4_ipu_wr128(%s, &(%s));" % (m.group(2).strip("()uU"), m.group(3).strip())
        return "gt4_ipu_wr(%s, (unsigned int)(%s));" % (m.group(2).strip("()uU"), m.group(3).strip())
    text = re.sub(access + r"\s*=(?!=)\s*([^;]+);", store, text, flags=re.I)
    def load(m):
        wide = re.search(r"64|long long", m.group(1))
        # keep the access's type: libmpeg tests BUSY as `CTRL < 0` through a volatile int
        return "((%s)%s(%s))" % (m.group(1).strip(), "gt4_ipu_rd64" if wide else "gt4_ipu_rd", m.group(2).strip("()uU"))
    text = re.sub(access, load, text, flags=re.I)
    return text


def main():
    files = [f for f in SRC.rglob("*") if f.suffix in (".c", ".cpp")] + list(RUNTIME.glob("*.c"))
    changed = 0
    for f in sorted(files):
        text = f.read_text(errors="replace")
        if not re.search(ADDR, text, re.I) or f.name in ("ipu_init.c",):
            continue
        new = transform(text)
        left = re.findall(r"[^\n]*%s[^\n]*" % ADDR, new, re.I)
        left = [l for l in left if "gt4_ipu_" not in l and "#define" not in l]
        for l in left:
            print(f"{f.relative_to(ROOT)}: left on the trap: {l.strip()}")
        if new == text:
            continue
        new = DECLS + new
        f.write_text(new)
        changed += 1
        if f.is_relative_to(SRC):
            dst = OVERRIDE / f.relative_to(SRC)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dst)
    print(f"{changed} files rewritten")


if __name__ == "__main__":
    main()
