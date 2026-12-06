"""Diff the ISO9660 file trees of two images: added / removed / resized / byte-changed files (md5 per file).

usage: py -3 -I tools/iso_diff.py A.iso B.iso [--out FILE] [--lst FILE_A FILE_B]
Reads with seek; extracts nothing. --lst also writes each image's full listing (lba size md5 path).
"""
import sys, hashlib
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso_ls

def md5(f, lba, size):
    h = hashlib.md5(); f.seek(lba * 2048); n = size
    while n > 0:
        b = f.read(min(n, 1 << 22))
        if not b: break
        h.update(b); n -= len(b)
    return h.hexdigest()

def tree(path):
    f, out = iso_ls.listing(path)
    return {p: (l, s, md5(f, l, s)) for l, s, p in out}

if __name__ == '__main__':
    a = sys.argv[1:]
    out = sys.stdout
    if '--out' in a:
        i = a.index('--out'); out = open(a[i + 1], 'w'); del a[i:i + 2]
    lst = None
    if '--lst' in a:
        i = a.index('--lst'); lst = a[i + 1:i + 3]; del a[i:i + 3]
    A, B = tree(a[0]), tree(a[1])
    if lst:
        for T, nm in ((A, lst[0]), (B, lst[1])):
            with open(nm, 'w') as g:
                for p, (l, s, h) in sorted(T.items(), key=lambda kv: kv[1][0]): g.write('%8d %12d %s %s\n' % (l, s, h, p))
    for p in sorted(set(A) | set(B), key=lambda p: (B.get(p) or A.get(p))[0]):
        if p not in A: print('ADDED   %-34s lba %7d size %12d' % (p, B[p][0], B[p][1]), file=out)
        elif p not in B: print('REMOVED %-34s lba %7d size %12d' % (p, A[p][0], A[p][1]), file=out)
        else:
            x, y = A[p], B[p]
            tag = 'SAME   ' if x[2] == y[2] else ('RESIZED' if x[1] != y[1] else 'CHANGED')
            print('%s %-34s size %d -> %d  lba %d -> %d  %s' % (tag, p, x[1], y[1], x[0], y[0], '' if tag == 'SAME   ' else y[2]), file=out)
