"""Scan the sector-aligned C5 (compressed) blobs in a byte range of a GT4.VOL and classify their payloads.

usage: py -3 -I tools/vol_tail_scan.py ISO_or_VOL START_SECTOR [END_SECTOR] [--list FILE]
Each blob: sector, header size field, inflated length, deflate bytes used, eof flag, payload magic (ADCH + version printed).
"""
import sys, os, struct, zlib, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vol_ls as v
a = [x for x in sys.argv[1:]]
lst = None
if '--list' in a:
    i = a.index('--list'); lst = open(a[i + 1], 'w'); del a[i:i + 2]
f = open(a[0], 'rb'); base, size = v.locate_vol(f)
s0 = int(a[1]); s1 = int(a[2]) if len(a) > 2 else size // 2048
cnt = collections.Counter(); tot = collections.Counter(); ok = bad = 0
sec = s0
while sec < s1:
    f.seek(base + sec * 2048); h = f.read(8)
    if h[:4] == v.C5_MAGIC:
        want = (-struct.unpack_from('<i', h, 4)[0]) & 0xFFFFFFFF
        f.seek(base + sec * 2048); d = f.read(min(max(want, 1 << 16), 64 << 20))
        z = zlib.decompressobj(-15)
        try:
            o = z.decompress(d[8:]); used = len(d) - 8 - len(z.unused_data)
            good = z.eof and len(o) == want
        except zlib.error:
            o = b''; used = 0; good = False
        mg = o[:8] if o[:4] == b'ADCH' else o[:4]
        mg = mg.decode('latin-1') if mg and all(32 <= c < 127 for c in mg) else mg.hex()
        cnt[mg] += 1; tot[mg] += len(o); ok += good; bad += (not good)
        if lst: lst.write('%d\t%d\t%d\t%d\t%s\t%s\n' % (sec, want, len(o), used + 8, int(good), mg))
        sec += max(1, (used + 8 + 2047) // 2048) if good else 1
    else:
        sec += 1
print('blobs ok=%d bad=%d' % (ok, bad))
for k, n in cnt.most_common(30): print('%6d  %-10s inflated bytes %d' % (n, k, tot[k]))
