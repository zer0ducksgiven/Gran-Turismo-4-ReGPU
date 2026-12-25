"""How evenly pictures are presented, menus included: reads GT4_PRESENTLOG's csv (src/host/presenter.cpp).
  py -3 tools/presentlog.py log.csv [...] [--from s] [--to s] [--worst n] [--by s]
Times are game seconds. new/s: pictures with something new (own and between); gap: ms between two presents.
--worst n: the n longest gaps and what came before and after; --by s: a line for each s seconds."""
import sys, csv
def q(v, p): v = sorted(v); return v[min(len(v) - 1, int(p * len(v)))] if v else 0
WHY = {-1: 'not planned', 1: 'off', 2: 'no VBLANK pair', 3: 'readback', 4: 'merged', 5: 'gap', 6: 'race', 7: 'late', 8: 'no room', 9: 'nothing moves', 10: 'half a flip', 11: 'less 2D', 12: 'other buffer', 13: 'held'}
args = sys.argv[1:]; opt = {'--from': 0.0, '--to': 1e9, '--worst': 0, '--by': 0}
for k in list(opt):
    if k in args: i = args.index(k); opt[k] = float(args[i + 1]); del args[i:i + 2]
print('%-24s %6s %6s %6s %6s %6s %6s %7s %6s %6s %6s %6s' % ('', 'fps', 'new/s', 'med', 'p95', 'p99', 'p99.9', 'max', '>12ms', '>20ms', 'n>=3', 'merged'))
def line(name, r):
    if len(r) < 3: print(name, 'nothing'); return
    g = [b['ms'] - a['ms'] for a, b in zip(r, r[1:])]; t = (r[-1]['ms'] - r[0]['ms']) / 1000; own = [x for x in r if x['kind'] == 0]
    print('%-24s %6.1f %6.1f %6.2f %6.2f %6.2f %6.2f %7.1f %6d %6d %5.0f%% %6d' % (name[-24:], len(g) / t, sum(x['kind'] < 2 for x in r) / t, q(g, .5), q(g, .95), q(g, .99), q(g, .999), max(g),
        sum(x > 12 for x in g), sum(x > 20 for x in g), 100 * sum(x['pictures'] >= 3 for x in own) / max(1, len(own)), sum(x['merged'] > 1 for x in own)))
for f in args:
    r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(f)) if x.get('wait')]
    r = [x for x in r if opt['--from'] <= x['game'] < opt['--to']]
    name = '/'.join(f.replace('\\', '/').split('/')[-2:]); line(name, r)
    if opt['--by'] and r:
        s = opt['--by']; k = int(r[0]['game'] / s)
        while k * s < r[-1]['game']: line('  %.0f-%.0f s' % (k * s, k * s + s), [x for x in r if k * s <= x['game'] < k * s + s]); k += 1
    why = {}
    for x in r:
        if x['kind'] == 0 and x['pictures'] < 2: why[x['pictures']] = why.get(x['pictures'], 0) + 1
    if why: print('    alone: ' + ', '.join('%s %d' % (WHY.get(int(-k), '?'), n) for k, n in sorted(why.items(), key=lambda y: -y[1])))
    for a, b in sorted(zip(r, r[1:]), key=lambda x: x[0]['ms'] - x[1]['ms'])[:int(opt['--worst'])]:
        print('    %7.1f ms at %7.2f s: kind %d (%d a frame, %d prims) -> kind %d (%d prims, merged %d, waited %.1f)' % (b['ms'] - a['ms'], a['game'], a['kind'], a['pictures'], a['prims'], b['kind'], b['prims'], b['merged'], b['wait']))
