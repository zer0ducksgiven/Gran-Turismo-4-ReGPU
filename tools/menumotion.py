"""What a screen shows of a menu's motion (GT4_PRESENTLOG=file.csv and its .done).

Each picture shows a moment of the game's motion (shows) and is seen from when the GPU is done with
it. A screen of --hz samples the newest one: from one refresh to the next the motion should move on
by one refresh. Steps off by more than --bad ms (more than one picture at 180 a second) are hitches: summed here, the worst listed.
usage: menumotion.py p.csv [--from s] [--to s] [--hz 60] [--bad 5] [--worst 10]"""
import argparse, bisect, csv
ap = argparse.ArgumentParser()
ap.add_argument('file'); ap.add_argument('--from', dest='a', type=float, default=0); ap.add_argument('--to', dest='b', type=float, default=1e9)
ap.add_argument('--hz', type=float, default=60); ap.add_argument('--bad', type=float, default=6); ap.add_argument('--worst', type=int, default=10)
o = ap.parse_args()
rows = [r for r in csv.DictReader(open(o.file)) if r.get('shows')]
done = {}
for l in open(o.file + '.done'):
    p = l.strip().split(',')
    if len(p) == 2 and p[1]: done[int(p[0])] = float(p[1])
pics = [] # seen from, shows, game s, still, line
last = 0
for i, r in enumerate(rows, 1):
    if i not in done or float(r['shows']) == 0: continue
    seen = max(done[i], last); last = seen
    pics.append((seen, float(r['shows']), float(r['game']), int(r['pictures']) == -9 or int(r['prims']) == 0, r))
slow = [(done[i] - float(r['ms']), float(r['game'])) for i, r in enumerate(rows, 1) if i in done and o.a <= float(r['game']) < o.b and done[i] - float(r['ms']) > 15]
pics = [p for p in pics if o.a <= p[2] < o.b]
if len(pics) < 10: raise SystemExit('too few pictures')
at = [p[0] for p in pics]; T = 1000 / o.hz
tot = {'steps': 0, 'bad': 0, 'big': 0}; sq = 0; ev = {}
PH = 4
for ph in range(PH):
    t = at[0] + T * (1 + ph / PH); prev = None
    while t < at[-1]:
        p = pics[bisect.bisect_right(at, t) - 1]
        # (a frame in which nothing moved is no step of its own: only a jump of more than one past it counts)
        e = p[1] - prev[1] - T if prev else 0
        if prev is not None and not ((p[3] or prev[3]) and abs(e) < 18):
            tot['steps'] += 1; sq += min(abs(e), 100) ** 2
            if abs(e) > o.bad: tot['bad'] += 1
            if abs(e) > 12: tot['big'] += 1; k = round(p[2] * 5); ev[k] = max(ev.get(k, (0,)), (abs(e), e, p[2]))
        prev = p; t += T
n = max(1, tot['steps']); secs = n / PH / o.hz
print('%s: %d pictures; %.1f s of motion; uneven steps %.1f%% (%.1f a second), a refresh or more wrong %.2f a second, rms %.2f ms' %
      (o.file, len(pics), secs, 100 * tot['bad'] / n, tot['bad'] / PH / secs, tot['big'] / PH / secs, (sq / n) ** .5))
for a in sorted(slow, reverse=True)[:o.worst]: print('   at %7.2f s: a picture took the GPU %.1f ms' % (a[1], a[0]))
for a in sorted(ev.values(), reverse=True)[:o.worst]: print('   at %7.2f s: a step %+.1f ms off' % (a[2], a[1]))
