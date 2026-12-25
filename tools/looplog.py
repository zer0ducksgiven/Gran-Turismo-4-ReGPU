"""Where the game's own loop missed VBLANKs: reads GT4_LOOPLOG's csv (src/hal/stall_log.cpp).
  py -3 tools/looplog.py loop.csv [...] [--from s] [--to s] [--list]"""
import sys, csv
args = sys.argv[1:]; opt = {'--from': 0.0, '--to': 1e9}
for k in list(opt):
    if k in args: i = args.index(k); opt[k] = float(args[i + 1]); del args[i:i + 2]
show = '--list' in args; args = [a for a in args if a != '--list']
for f in args:
    r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(f)) if x.get('wait')]
    r = [x for x in r if opt['--from'] <= x['game'] < opt['--to']]
    miss = [x for x in r if x['vblanks'] > 1]
    print('%-28s %5d passes, %3d late (%d VBLANKs lost), over 3 VBLANKs %d, over 6 %d, longest %d' % ('/'.join(f.replace('\\', '/').split('/')[-2:]), len(r), len(miss),
        sum(x['vblanks'] - 1 for x in miss), sum(x['vblanks'] > 3 for x in miss), sum(x['vblanks'] > 6 for x in miss), max([x['vblanks'] for x in r] or [0])))
    if show:
        for x in miss: print('   %7.2f s  %3d VBLANKs  update %6.1f  draw %6.1f  wait %6.1f ms' % (x['game'], x['vblanks'], x['update'], x['draw'], x['wait']))
