#!/usr/bin/env python3
"""Finds direct calls to float-returning functions whose caller never takes the result off the
x87 stack (a leak of one of its eight slots), and calls to non-float functions whose caller pops
a result that was never pushed (an underflow: the x87 indefinite NaN, and the depth off by one).

Works on the compiled objects (build/game/obj) with llvm-objdump, so it sees every declaration
form (`__asm__` aliases, member functions bound to game functions) that the source checkers
(check_float_returns.py, check_int_returns.py) cannot match by name. Which functions return a
float is read from the objects themselves: a function whose every `ret` is reached with an x87
value loaded (the last x87 instruction before `ret` is a load or arithmetic, not a store/pop).

Usage: py -3 tools/check_x87_leaks.py [--jobs N]"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OBJ = ROOT / "build" / "game" / "obj"
OBJDUMP = ROOT / "tools" / "llvm" / "bin" / ("llvm-objdump.exe" if os.name == "nt" else "llvm-objdump")
INS = re.compile(r"^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$")
REL = re.compile(r"IMAGE_REL_I386_REL32\s+(\S+)")
FUNC = re.compile(r"^[0-9a-f]+ <(.+)>:$")
X87_POP = re.compile(r"^(fstp|fistp|fisttp|fcomp|fcompp|fucomp|fucompp|fucomip|fcomip|faddp|fsubp|fsubrp|fmulp|fdivp|fdivrp|ffreep|fbstp)")
X87_ANY = re.compile(r"^f[a-z]")


def dump(o):
    try:
        out = subprocess.run([str(OBJDUMP), "-d", "-r", "--no-show-raw-insn", str(o)], capture_output=True, text=True, errors="replace").stdout
    except Exception:
        return []
    funcs, cur = [], None
    pending_rel = None
    for line in out.splitlines():
        m = FUNC.match(line.strip())
        if m:
            cur = [m.group(1), []]
            funcs.append(cur)
            continue
        if cur is None:
            continue
        r = REL.search(line)
        if r and cur[1]:
            cur[1][-1][2] = r.group(1)
            continue
        m = INS.match(line)
        if m:
            cur[1].append([m.group(2), m.group(3), None])
    return [(o, name, ins) for name, ins in funcs]


def returns_float(ins):
    """True when the function leaves a value on the x87 stack at each ret."""
    rets = [i for i, x in enumerate(ins) if x[0].startswith("ret")]
    if not rets:
        return None
    verdicts = set()
    for r in rets:
        v = "int"
        for j in range(r - 1, max(-1, r - 40), -1):
            op = ins[j][0]
            if op.startswith("call"):
                v = ("callres", ins[j][2])  # tail value from a call: decided by the callee
                break
            if X87_ANY.match(op):
                v = "int" if X87_POP.match(op) or op in ("fldcw", "fnstcw", "fstcw", "fnstsw", "fwait", "fxch") else "float"
                break
            if op.startswith("j"):
                break
        verdicts.add(v if isinstance(v, str) else "call:" + str(v[1]))
    return verdicts


def main():
    objs = list(OBJ.rglob("*.o"))
    jobs = int(sys.argv[sys.argv.index("--jobs") + 1]) if "--jobs" in sys.argv else os.cpu_count()
    with ThreadPoolExecutor(jobs) as ex:
        funcs = [f for fl in ex.map(dump, objs) for f in fl]
    kind = {}
    for o, name, ins in funcs:
        v = returns_float(ins)
        if v:
            kind[name] = v
    # resolve a function that returns its last callee's value
    def resolve(name, depth=0):
        v = kind.get(name)
        if not v or depth > 6:
            return None
        out = set()
        for k in v:
            if k.startswith("call:"):
                r = resolve(k[5:], depth + 1)
                if r:
                    out.add(r)
            else:
                out.add(k)
        return out.pop() if len(out) == 1 else None
    leaks, unders = [], []
    for o, name, ins in funcs:
        for i, (op, args, rel) in enumerate(ins):
            if not op.startswith("call") or not rel:
                continue
            callee = resolve(rel)
            if callee not in ("float", "int"):
                continue
            # what does the caller do with st0 next?
            nxt = None
            for j in range(i + 1, min(len(ins), i + 25)):
                op2 = ins[j][0]
                if X87_ANY.match(op2):
                    nxt = op2
                    break
                if op2.startswith(("call", "ret", "jmp")) or op2.startswith("j"):
                    nxt = op2
                    break
            consumes = nxt is not None and X87_ANY.match(nxt) and (X87_POP.match(nxt) or nxt in ("fxch", "fst", "fsts", "fstl", "fld", "flds") or nxt.startswith(("fadd", "fsub", "fmul", "fdiv", "fcom", "fucom", "fchs", "fabs", "fsqrt", "fist")))
            if callee == "float" and not consumes and not (nxt or "").startswith(("ret", "jmp")):
                leaks.append((o, name, rel, nxt))
            if callee == "int" and nxt and X87_POP.match(nxt) and nxt.startswith("fstp") and ins[min(len(ins) - 1, i + 1)][0] == nxt:
                unders.append((o, name, rel, nxt))
    for o, name, rel, nxt in leaks:
        print(f"LEAK  {name}: call {rel} (float) then {nxt}   [{o.relative_to(OBJ)}]")
    for o, name, rel, nxt in unders:
        print(f"UNDER {name}: call {rel} (not float) then {nxt}   [{o.relative_to(OBJ)}]")
    print(f"{len(funcs)} functions, {len(leaks)} leaks, {len(unders)} underflows")


if __name__ == "__main__":
    main()
