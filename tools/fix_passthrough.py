#!/usr/bin/env python3
"""Applies tools/check_passthrough.py findings to the decomp C, where the fix is mechanical.

  signature  F takes fewer parameters than the registers it reads: append `int gt4_aN` ones.
  call       F calls G with fewer arguments than the registers F passes through: append F's own
             parameters for those registers (0 for a register in the gap that F did not pass),
             and widen G's declaration in that file to take them.

Only for functions whose parameters are all one-register integers or pointers (a float,
64-bit or struct parameter breaks the one-parameter-per-register mapping): those are listed,
not changed. Each changed file is written to src/game/override/<rel> too, so a re-import keeps it.
Usage: py -3 tools/fix_passthrough.py findings.json [--dry]"""
import json
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD_SRC = ROOT / "build" / "game" / "src"
OVERRIDE = ROOT / "src" / "game" / "override"
REGS = ["a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3"]
DRY = "--dry" in sys.argv
TYPE_WORDS = {"int", "char", "short", "long", "unsigned", "signed", "void", "s8", "u8", "s16", "u16", "s32", "u32",
              "s64", "u64", "float", "double", "f32", "bool", "const", "struct"}
BAD_TYPE = re.compile(r"\b(float|double|f32|f64|s64|u64|long\s+long|__int64)\b|\.\.\.|&")


def split_params(p):
    out, depth, cur = [], 0, ""
    for ch in p:
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur)
    return [x.strip() for x in out]


def find_def(text, name):
    """(start of params, end of params) of name's definition (the one followed by a body)."""
    for m in re.finditer(r"\b%s\s*\(" % re.escape(name), text):
        i, depth = m.end(), 1
        while i < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
        rest = text[i:i + 200]
        if re.match(r"\s*(throw\s*\(\s*\)|__attribute__\s*\(\(.*?\)\))?\s*\{", rest, re.S):
            return m.end(), i - 1
    return None


def param_names(params):
    names = []
    for p in params:
        if p in ("void", ""):
            continue
        p = p.split("=")[0].strip()
        m = re.search(r"([A-Za-z_]\w*)\s*(\[[^\]]*\])?$", p)
        is_name = m and len(p.split()) > 1 and m.group(1) not in ("int", "char", "void", "unsigned", "signed", "short", "long", "s32", "u32", "s16", "u16", "s8", "u8")
        if "(*" in p:
            m = re.search(r"\(\s*\*\s*(\w+)\s*\)", p)
            is_name = bool(m)
        names.append(m.group(1) if is_name else None)
    return names


def fix_file(path, findings, report):
    text = path.read_text(errors="replace")
    orig = text
    by_fn = {}
    for f in findings:
        by_fn.setdefault(f["function"], []).append(f)
    for fn, fs in by_fn.items():
        span = find_def(text, fn)
        if not span:
            report.append(f"{path}: {fn}: definition not found")
            continue
        a, b = span
        params = [] if text[a:b].strip() in ("", "void") else split_params(text[a:b])
        if any(BAD_TYPE.search(p) for p in params):
            report.append(f"{path}: {fn}: non-integer parameters, by hand")
            continue
        need = max([f["need"] for f in fs if f["kind"] == "signature"] + [0])
        calls = [f for f in fs if f["kind"] == "call"]
        for c in calls:
            for r in c["passthrough"]:
                need = max(need, REGS.index(r) + 1)
        names = param_names(params)
        # name unnamed parameters, then add missing ones
        newp = []
        for i, p in enumerate(params):
            if names[i] is None:
                base = p.split("=")[0].strip()
                newp.append(f"{base} gt4_a{i}" + (" =" + p.split("=", 1)[1] if "=" in p else ""))
                names[i] = f"gt4_a{i}"
            else:
                newp.append(p)
        has_default = any("=" in p for p in newp)
        for i in range(len(newp), need):
            newp.append(f"int gt4_a{i}" + (" = 0" if has_default else ""))
            names.append(f"gt4_a{i}")
        if newp != params:
            text = text[:a] + ", ".join(newp) + text[b:]
        # calls: append arguments
        for c in calls:
            callee, have, cneed = c["callee"], c["have"], c["need"]
            body_span = find_def(text, fn)
            body_start = text.find("{", body_span[1])
            # the call on the reported line, inside fn's body
            lines = text.split("\n")
            ln = c["line"] - 1
            line_off = sum(len(l) + 1 for l in lines[:ln])
            m = None
            for mm in re.finditer(r"\b%s\s*\(" % re.escape(callee), text):
                if mm.start() > body_start and mm.start() >= line_off:
                    m = mm
                    break
            if not m:
                report.append(f"{path}: {fn}: call to {callee} not found")
                continue
            i, depth = m.end(), 1
            while depth:
                depth += {"(": 1, ")": -1}.get(text[i], 0)
                i += 1
            close = i - 1
            inner = text[m.end():close]
            args = [] if not inner.strip() else split_params(inner)
            if len(args) != have:
                report.append(f"{path}: {fn}: call to {callee} has {len(args)} args, checker said {have}")
                continue
            extra = []
            for k in range(have, cneed):
                # an unnamed parameter's "name" is its type (`int`): nothing to pass, 0 as for a gap
                ok = k < len(names) and REGS[k] in c["passthrough"] and names[k] not in TYPE_WORDS
                extra.append(names[k] if ok else "0")
            joined = ", ".join(args + extra)
            text = text[:m.end()] + joined + text[close:]
            text = widen_decl(path, text, callee, cneed, report)
    if text != orig:
        if DRY:
            report.append(f"{path}: would change")
            return True
        path.write_text(text)
        rel = path.relative_to(BUILD_SRC)
        dst = OVERRIDE / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dst)
        return True
    return False


def widen_decl(path, text, callee, need, report):
    """Gives each prototype of callee in the file at least `need` parameters."""
    out, pos = [], 0
    for m in re.finditer(r"\b%s\s*\(" % re.escape(callee), text):
        i, depth = m.end(), 1
        while i < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
        after = text[i:i + 80]
        if not re.match(r"\s*(throw\s*\(\s*\)|__attribute__\s*\(\(.*?\)\)|__asm__\s*\(\"[^\"]*\"\))*\s*;", after):
            continue  # a call, not a declaration
        # declarations start with a type: look back for a type token before the name
        before = text[max(0, m.start() - 80):m.start()]
        if re.search(r"[=(,]\s*$|return\s*$", before):
            continue
        inner = text[m.end():i - 1]
        if inner.strip() == "" and not path.suffix.startswith(".cpp"):
            continue  # unprototyped C: takes anything
        params = [] if inner.strip() in ("", "void") else split_params(inner)
        if "..." in inner or len(params) >= need:
            continue
        add = [f"int" for _ in range(len(params), need)]
        if any("=" in p for p in params):
            add = ["int = 0" for _ in add]
        out.append((m.end(), i - 1, ", ".join(params + add)))
    for a, b, s in reversed(out):
        text = text[:a] + s + text[b:]
    return text


def main():
    d = json.load(open(sys.argv[1]))
    files = {}
    for f in d:
        files.setdefault(f["file"], []).append(f)
    report, changed = [], 0
    for rel, fs in sorted(files.items()):
        p = ROOT / rel.replace("\\", "/")
        if fix_file(p, fs, report):
            changed += 1
    print(f"{changed} files changed of {len(files)}")
    for r in report:
        print(r)


if __name__ == "__main__":
    main()
