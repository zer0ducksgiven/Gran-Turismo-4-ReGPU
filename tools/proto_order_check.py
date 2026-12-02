"""Declarations of game functions whose int/float parameter order differs from their definition.

On the EE ints and floats travel in separate register files (a0.. / f12..), so a decomp declaring
f(float,float,float,int) for a function defined f(int,float,float,float) still matched there.
Natively the arguments land shuffled (func_00369888 -> func_00369640: the George V replay desync).

Usage: py -3 -I tools/proto_order_check.py [override root]   (exit 1 if any are found)"""
import re, sys
from pathlib import Path
roots = [Path(sys.argv[1] if len(sys.argv) > 1 else r'D:\GT4\src\game\override'),Path(r'D:\GT4\build\game\src')]
DECL = re.compile(r'(?:extern\s+"C"\s+)?([A-Za-z_][\w\s\*]*?)\b((?:func|D)_[0-9A-F]{8}|[A-Z]\w+__\w+)\s*\(([^()]*)\)\s*(throw\s*\(\s*\))?\s*(__attribute__\s*\(\(.*?\)\))?\s*([;{])')
FL = re.compile(r'\b(float|f32|double|f64)\b')
def kinds(params):
    p = params.strip()
    if p in ('', 'void'): return ()
    out = []
    for a in p.split(','):
        a = a.strip()
        if a == '...': out.append('...'); continue
        out.append('f' if FL.search(a) and '*' not in a else 'i')
    return tuple(out)
defs, decls = {}, []
over = {}
for r in roots:
    for f in r.rglob('*.c*'):
        if r == roots[1] and (roots[0] / f.relative_to(r)).exists(): continue  # overridden
        t = f.read_text(errors='replace')
        t = re.sub(r'/\*.*?\*/', '', t, flags=re.S); t = re.sub(r'//[^\n]*', '', t)
        for m in DECL.finditer(t):
            ret, name, params, end = m.group(1), m.group(2), m.group(3), m.group(6)
            if 'return' in ret or '=' in params: continue
            k = kinds(params)
            if end == '{' and f.stem == name: defs[name] = (k, str(f))
            elif end == ';': decls.append((name, k, str(f)))
bad = 0
for name, k, f in decls:
    if name not in defs or '...' in k: continue
    dk, df = defs[name]
    if k != dk and sorted(k) == sorted(dk) and len(k) == len(dk) and 'f' in k and 'i' in k:
        bad += 1; print(f'{name}: decl {"".join(k)} in {f}\n   def {"".join(dk)} in {df}')
print('order mismatches:', bad)
sys.exit(1 if bad else 0)
