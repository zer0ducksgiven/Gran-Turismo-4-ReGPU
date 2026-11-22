#!/usr/bin/env python3
"""Finds decomp functions whose C signature has no float, but whose MIPS hands its own incoming
f12 untouched (no FPU write, delay slots included, no branch) to its first callee, whose C
definition does take a float. The decomp then calls that callee one float short, and natively it
reads a stack slot. Fix with an override that takes the float and passes it on (the next level
up then shows here). Calls through a pointer (jalr) are not followed: check those by hand
(func_004595C8 / func_00459610 were found that way).

Usage: py -3 tools/check_float_passthrough_sig.py"""
import re,pathlib,struct,sys
ROOT=pathlib.Path(__file__).resolve().parent.parent; SRC=ROOT/'build/game/src'
syms={}
for l in open(ROOT/'third_party/gt4-decomp/config/symbol_addrs.txt'):
    m=re.match(r'(\w+) = 0x([0-9A-Fa-f]+);',l)
    if m: syms.setdefault(m.group(1),int(m.group(2),16))
ram=(ROOT/'build/core/ram.bin').read_bytes()
w=lambda a:struct.unpack_from('<I',ram,a)[0]
defs={}
for f in SRC.rglob('*.c*'):
    t=f.read_text(errors='replace')
    for m in re.finditer(r'\b(func_[0-9A-F]{8}|\w+__\w+)\s*\(([^;{)]*)\)\s*(?:const\s*)?\{',t):
        defs.setdefault(m.group(1),(f,m.group(2)))
def hasf(p): return bool(re.search(r'\b(f32|float)\b(?!\s*\*)',p))
def wf(ins):
    op=ins>>26
    if op==0x31: return ins>>16&31
    if op==0x11:
        rs=ins>>21&31
        if rs==4: return ins>>11&31
        if rs in (0x10,0x14): return ins>>6&31
    return None
a2n={}
for k,v in syms.items(): a2n.setdefault(v,k)
for name,(f,params) in sorted(defs.items()):
    if hasf(params): continue
    a=syms.get(name) or (int(name[5:],16) if name.startswith('func_') else None)
    if not a or a+800>len(ram): continue
    for i in range(200):
        ins=w(a+4*i); op=ins>>26
        if wf(ins)==12: break
        if op==3 or (op==2):
            if wf(w(a+4*i+4))==12: break
            tgt=(ins&0x3FFFFFF)<<2; tn=a2n.get(tgt,'func_%08X'%tgt)
            if tn not in defs: tn='func_%08X'%tgt
            d=defs.get(tn)
            if d and hasf(d[1]):
                print('%s %s -> %s | (%s) || (%s)'%(f.relative_to(SRC),name,tn,params.strip()[:60],d[1].strip()[:70]))
            break
        if ins==0x03E00008 or (op in (4,5,1,0x14,0x15) ) : break  # stop at branches: keep it straight-line
