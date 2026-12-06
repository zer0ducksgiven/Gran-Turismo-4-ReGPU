"""Census of Adhoc scripts: opcode histograms and the native classes/members the scripts reference.

usage: py -3 -I tools/adc_census.py OUTDIR  retail_methods.txt  SET:glob [SET:glob ...]
e.g.   py -3 -I tools/adc_census.py D:/GT4_specii/scripts/out third_party/gt4-decomp/config/adhoc_methods.txt
           beta:"D:/GT4_specii/scripts/beta/[cps]*" specii:"D:/GT4_specii/scripts/specii/*"
Writes OUTDIR/<set>_hist.txt, <set>_defs.txt (names the scripts define), <set>_static.txt (Class.member pairs reached
through the 'menu' native namespace), <set>_members.txt (attribute / member names used on objects), and natives_diff.txt.
Files that do not parse (old ADCH001-003 test scripts) are listed and skipped.
"""
import sys, os, glob, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import adc_dump as a

out, methods = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
sets = {}
for s in sys.argv[3:]:
    k, g = s.split(':', 1); sets[k] = sorted(glob.glob(g))

cls_members = collections.defaultdict(set)   # retail native class -> member names
for l in open(methods, encoding='latin-1'):
    if l.startswith('#') or not l.strip(): continue
    c, m = l.split()[:2]
    if m.startswith('global_'): continue
    cls_members[c].add(m)
    if m[:4] in ('get_', 'set_'): cls_members[c].add(m[4:])
all_native_members = set().union(*cls_members.values())


def comps(path):
    return path[:-1] if len(path) > 1 else path


res = {}
for k, files in sets.items():
    hist = collections.Counter(); defs = set(); static = collections.Counter(); members = collections.Counter(); skipped = []
    for f in files:
        d = open(f, 'rb').read()
        try:
            ver, c, end = a.parse(d)
            assert end == len(d)
        except Exception as e:
            skipped.append((os.path.basename(f), str(e))); continue
        for code in a.walk(c):
            defs.update(code.syms)
            last = None  # (class, instruction index) of the latest reference to a native class / well-known instance
            for ii, (line, op, nm, args, at) in enumerate(code.insts):
                hist[nm] += 1
                if nm in ('AttributePush', 'MemberLoad') and last and ii - last[1] <= 4:
                    mem = args[-1] if nm == 'AttributePush' else args[0][0]
                    static[(last[0], mem)] += 1; last = None
                elif nm in ('VariablePush', 'VariableLoad'):
                    q = comps(args[0])
                    if q[:2] == ['main', 'game'] and len(q) == 2: last = ('MGame', ii)
                    elif q[:2] == ['main', 'sound'] and len(q) == 2: last = ('MSound', ii)
                    elif q[:2] == ['main', 'network'] and len(q) == 2: last = ('MNetwork', ii)
                    elif 'menu' in q and len(q) == q.index('menu') + 2: last = (q[-1], ii)
                if nm in ('FunctionDefine', 'MethodDefine', 'StaticDefine', 'LocalDefine', 'AttributeDefine', 'ClassDefine'):
                    defs.add(args[0])
                if nm in ('ModuleDefine',): defs.add(args[0][-1])
                if nm == 'ClassDefine': defs.update(args[1])
                if nm in ('VariablePush', 'VariableLoad'):
                    p = comps(args[0])
                    if 'menu' in p and len(p) > p.index('menu') + 2:
                        static[(p[p.index('menu') + 1], p[p.index('menu') + 2])] += 1
                if nm == 'MemberLoad':
                    members[args[0][0]] += 1
                if nm == 'AttributePush':
                    members[args[-1]] += 1
    res[k] = (hist, defs, static, members, skipped, len(files))
    open('%s/%s_hist.txt' % (out, k), 'w').write(''.join('%d\t%s\n' % (v, n) for n, v in hist.most_common()))
    open('%s/%s_defs.txt' % (out, k), 'w').write(''.join(x + '\n' for x in sorted(defs)))
    open('%s/%s_static.txt' % (out, k), 'w').write(''.join('%s\t%s\t%d\t%s\n' % (c, m, n, 'retail' if m in cls_members.get(c, ()) else ('retail-class-only' if c in cls_members else 'NOT-IN-RETAIL')) for (c, m), n in sorted(static.items())))
    open('%s/%s_members.txt' % (out, k), 'w').write(''.join('%s\t%d\t%s\n' % (m, n, 'native' if m in all_native_members else ('defined' if m in defs else '?')) for m, n in sorted(members.items())))
    print(k, len(files), 'files', sum(hist.values()), 'insts', 'skipped', skipped)

with open(out + '/natives_diff.txt', 'w') as o:
    base = res.get('beta')
    for k, (hist, defs, static, members, skipped, n) in res.items():
        o.write('== %s\n' % k)
        newc = sorted({c for (c, m) in static if c not in cls_members and c not in defs})
        o.write('classes referenced that retail adhoc_methods.txt lacks: %s\n' % newc)
        o.write('Class.member pairs referenced: %d, of which in retail: %d\n' % (len(static), sum(1 for (c, m) in static if m in cls_members.get(c, ()))))
        for (c, m), n in sorted(static.items()):
            if m not in cls_members.get(c, ()) and m: o.write('  NOT in retail: %s.%s (%d uses)%s\n' % (c, m, n, '' if base is None or k == 'beta' or (c, m) not in base[2] else ' [also in beta scripts]'))
        un = sorted(m for m in members if m not in all_native_members and m not in defs)
        o.write('member names that are neither retail natives nor script-defined: %d\n' % len(un))
        o.write('  ' + ' '.join(un) + '\n')
