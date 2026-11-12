#!/usr/bin/env python3
"""Compile the imported game sources (build/game/src, from tools/port_import.py) for x86-32 and
triage the failures.

Every source compiles on its own with clang (target i686-w64-windows-gnu: GCC struct and bitfield
layout and Itanium C++ names like ee-gcc's, COFF objects that lld-link combines with the MSVC-ABI
host code). Results go to build/game/triage.json and a summary to build/game/triage.md: per file
ok or the first error, bucketed into categories, so the work can be picked off a class at a time.

Usage: py -3 tools/port_build.py [--jobs N] [--only SUBSTRING] [--force]
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAME = ROOT / "build" / "game"
SRC = GAME / "src"
OBJ = GAME / "obj"
INC = GAME / "include"
CLANG = ROOT / "tools" / "llvm" / "bin" / "clang.exe"

COMMON = [
    # i686-pc-windows-itanium: COFF objects, Itanium C++ names, GCC struct and bitfield layout with
    # 8-byte long long (like the EE); cdecl member functions (MinGW makes them thiscall, which breaks
    # calls between the decomp's C and C++ halves, which call each other by asm names) and no
    # callee-popped struct-return pointer (Cygwin pops it, which breaks the many callers that declare
    # such a function as taking the buffer as a plain first argument). MinGW also lays out
    # bitfields the MSVC way, which the EE's structs do not.
    "--target=i686-pc-windows-itanium", "-c", "-O2", "-g0", "-w",
    "-nostdlibinc",                 # no host libc: the game's own shim headers stand in
    "-fno-strict-aliasing",         # m2c output type-puns freely
    "-fwrapv",                      # MIPS integer arithmetic wraps
    "-fno-exceptions", "-fno-rtti", # the game's own RTTI/EH tables are data, not the compiler's
    "-ffunction-sections", "-fdata-sections",
    # (no -fno-auto-import: windows-itanium has no MinGW auto-import, so no .refptr indirection)
    "-Xclang", "-fwchar-type=int", "-Xclang", "-fsigned-wchar",  # EE wchar_t is a 4-byte int (MinGW's is 2)
    # libc functions the game needs with EE semantics, kept apart from the host C runtime's
    # (src/game/runtime/rt.c): wcslen over 4-byte wchar_t.
    "-Dwcslen=gt4rt_wcslen", "-Dsqrtf=gt4rt_sqrtf",
    # The game also carries its own libc (malloc/free over its heap, file I/O on the PS2 kernel):
    # renamed so they never replace the host C runtime's under /FORCE:MULTIPLE (tools/port_link.py
    # refuses a clash).
    *[f"-D{n}=gt4libc_{n}" for n in ("malloc", "free", "calloc", "realloc", "abort", "fclose", "fflush", "fseek", "fwrite",
                                     "fread", "fopen", "memcpy", "memmove", "memset", "strlen", "close", "putc", "__mb_cur_max")],
    "-fno-builtin-wcslen", "-fno-math-errno", "-fno-strict-return", "-fwrapv", "-fno-delete-null-pointer-checks",  # m2c/C++ functions that fall off the end return whatever is in eax, as on the EE
     # clang would otherwise emit calls to the CRT names (wide-strlen loops, __builtin_sqrtf)
    "-msse2", "-mfpmath=sse",       # IEEE single precision in registers, no x87 excess precision
    "-include", str(INC / "gt4port_prelude.h"),
    f"-I{INC}", f"-I{INC / 'stl'}", f"-I{INC / 'shim'}",  # merged tree (tools/port_import.py)
]
# GT4_STACK_PROTECTOR=1 (with --force): canaries on every frame with an array, so a decomp
# function that overruns a local (a stack object drafted smaller than the callee writes) reports
# itself through __stack_chk_fail (src/game/runtime/stack_check.c) instead of returning to garbage
if os.environ.get("GT4_STACK_PROTECTOR") == "1":
    COMMON.append("-fstack-protector-strong")
C_FLAGS = ["-x", "c", "-std=gnu89", "-Wno-error=implicit-function-declaration", "-Wno-error=implicit-int",
           "-Wno-error=int-conversion", "-Wno-error=incompatible-pointer-types", "-Wno-error=return-type"]
CXX_FLAGS = ["-x", "c++", "-std=gnu++14", "-fno-threadsafe-statics", "-Wno-error=register",
             "-Wno-error=c++11-narrowing", "-Wno-error=address-of-temporary", "-fno-delayed-template-parsing"]

CATEGORIES = [
    ("mips-asm", r"invalid instruction mnemonic|unknown use of instruction mnemonic|invalid operand for instruction|unknown token in expression|unexpected token|invalid register|couldn't allocate output register|impossible constraint|invalid output constraint|invalid input constraint|unsupported inline asm"),
    ("mode-TI", r"unable to emulate|mode\(TI\)|machine mode|mode attribute"),
    ("missing-header", r"file not found"),
    ("redefinition", r"redefinition of|conflicting types|redeclared|different language linkage|functions that differ only in their return type"),
    ("narrowing", r"cannot be narrowed|non-constant-expression cannot"),
    ("int-pointer", r"cast from pointer to smaller type|cannot initialize .* with an rvalue of type|incompatible (integer|pointer) to|reinterpret_cast from"),
    ("template", r"template|typename"),
    ("goto-init", r"jump bypasses|cannot jump from"),
    ("gnu-ext", r"__builtin|statement expression|zero size array|flexible array"),
    ("undeclared", r"use of undeclared identifier|unknown type name|no member named|no matching function|incomplete type"),
    ("access", r"is a private member|is a protected member|inaccessible"),
    ("other", r"."),
]
CATEGORY_RE = [(name, re.compile(pat)) for name, pat in CATEGORIES]


def first_error(stderr):
    for line in stderr.splitlines():
        if ": error:" in line or ": fatal error:" in line:
            return line.split("error:", 1)[1].strip()
    return stderr.strip().splitlines()[-1] if stderr.strip() else "unknown failure"


def categorize(message):
    for name, rx in CATEGORY_RE:
        if rx.search(message):
            return name
    return "other"


def compile_one(src):
    rel = src.relative_to(SRC).as_posix()
    obj = OBJ / (rel.rsplit(".", 1)[0] + ".o")
    if obj.exists() and obj.stat().st_mtime >= src.stat().st_mtime and not ARGS.force:
        return rel, None
    obj.parent.mkdir(parents=True, exist_ok=True)
    lang = CXX_FLAGS if src.suffix == ".cpp" else C_FLAGS
    cmd = [str(CLANG), *COMMON, *lang, str(src), "-o", str(obj)]
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    if r.returncode == 0:
        return rel, None
    if obj.exists():
        obj.unlink()
    msg = first_error(r.stderr)
    return rel, {"error": msg, "category": categorize(msg)}


def main():
    global ARGS
    p = argparse.ArgumentParser()
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--only", default="")
    p.add_argument("--force", action="store_true")
    p.add_argument("--pending", action="store_true",
                   help="compile only what tools/port_import.py wrote since the last clean build (build/game/pending.txt) "
                        "and what failed before, without walking the 30000 sources")
    ARGS = p.parse_args()
    if not CLANG.exists():
        sys.exit(f"{CLANG} missing (README: Build)")
    triage_path = GAME / "triage.json"
    previous = json.loads(triage_path.read_text()) if triage_path.exists() and not ARGS.only else {}
    pending_path = GAME / "pending.txt"
    if ARGS.pending and previous.get("total"):
        rels = set(pending_path.read_text().split()) if pending_path.exists() else set()
        rels |= set(previous.get("failures", {}))
        sources = [SRC / x for x in sorted(rels) if (SRC / x).is_file()]
        failures = dict(previous.get("failures", {}))
        start = time.time()
        with ThreadPoolExecutor(ARGS.jobs) as pool:
            for rel, failure in pool.map(compile_one, sources):
                if failure:
                    failures[rel] = failure
                else:
                    failures.pop(rel, None)
        previous["failures"] = failures
        previous["categories"] = Counter(f["category"] for f in failures.values())
        triage_path.write_text(json.dumps(previous, indent=1, sort_keys=True))
        pending_path.write_text("")
        print(f"{len(sources)} pending sources compiled in {time.time() - start:.0f} s; {len(failures)} failing")
        return
    sources = [s for s in sorted(SRC.rglob("*")) if s.suffix in (".c", ".cpp") and ARGS.only in s.as_posix()]
    failures = {k: v for k, v in previous.get("failures", {}).items()}
    start = time.time()
    done = 0
    with ThreadPoolExecutor(ARGS.jobs) as pool:
        for rel, failure in pool.map(compile_one, sources):
            done += 1
            if failure:
                failures[rel] = failure
            else:
                failures.pop(rel, None)
            if done % 2000 == 0:
                print(f"  {done}/{len(sources)} ({time.time() - start:.0f} s)", flush=True)
    all_sources = [s.relative_to(SRC).as_posix() for s in SRC.rglob("*") if s.suffix in (".c", ".cpp")]
    failures = {k: v for k, v in failures.items() if k in set(all_sources)}
    total = len(all_sources)
    ok = sum(1 for rel in all_sources if (OBJ / (rel.rsplit(".", 1)[0] + ".o")).exists())  # never-compiled files don't count
    cats = Counter(f["category"] for f in failures.values())
    triage_path.write_text(json.dumps({"total": total, "ok": ok, "categories": cats, "failures": failures}, indent=1, sort_keys=True))

    by_cat = defaultdict(Counter)
    for f in failures.values():
        by_cat[f["category"]][re.sub(r"'[^']*'", "'…'", f["error"])[:140]] += 1
    lines = [f"# Compile triage\n", f"{ok} of {total} sources compile for x86-32 ({100 * ok / total:.1f}%).\n",
             "| category | files |", "|---|---|"]
    lines += [f"| {c} | {n} |" for c, n in cats.most_common()]
    for c, _ in cats.most_common():
        lines.append(f"\n## {c}\n")
        lines += [f"- {n} x `{msg}`" for msg, n in by_cat[c].most_common(12)]
    (GAME / "triage.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{ok}/{total} compile ({100 * ok / total:.1f}%) in {time.time() - start:.0f} s; " +
          ", ".join(f"{c} {n}" for c, n in cats.most_common()))
    if not ARGS.only:
        pending_path.write_text("")


if __name__ == "__main__":
    main()
