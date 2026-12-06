"""Report regions of a GT4.VOL not covered by TOC0 entries, and count sector-aligned magics inside them.

usage: py -3 -I tools/vol_gaps.py ISO_or_VOL [--out FILE]
Magics counted at sector starts: C5 EE F7 FF (compressed entry), ADCH, CAR4, Tex1, MDLS, Pat0, and the VOL TOC magic.
"""
import sys, os, struct, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vol_ls as v
f = open(sys.argv[1], 'rb'); base, size = v.locate_vol(f); toc = v.read_toc(f, base)
ext = sorted((sec * 2048, sec * 2048 + nb) for p, k, sec, nb, x in v.walk(toc) if k != 1 and nb)
cov = []; 
for a, b in ext:
    b = (b + 2047) // 2048 * 2048
    if cov and a <= cov[-1][1]: cov[-1][1] = max(cov[-1][1], b)
    else: cov.append([a, b])
gaps = []; pos = 0
for a, b in cov:
    if a > pos: gaps.append((pos, a))
    pos = max(pos, b)
if pos < size: gaps.append((pos, size))
print('VOL size %d; TOC0 covers %d bytes in %d runs; gaps: %d totalling %d bytes' % (size, sum(b - a for a, b in cov), len(cov), len(gaps), sum(b - a for a, b in gaps)))
MG = {b'\xc5\xee\xf7\xff': 'C5', b'ADCH': 'ADCH', b'CAR4': 'CAR4', b'Tex1': 'Tex1', b'MDLS': 'MDLS', b'Pat0': 'Pat0', struct.pack('<I', v.MAGIC): 'VOLTOC'}
for a, b in gaps:
    if b - a < 4096: continue
    c = collections.Counter(); zero = 0; f.seek(base + a); n = b - a
    while n > 0:
        blk = f.read(min(n, 2048 * 2048))
        for i in range(0, len(blk), 2048):
            m = blk[i:i + 4]
            if m in MG: c[MG[m]] += 1
            if not any(blk[i:i + 2048]): zero += 1
        n -= len(blk)
    print('gap 0x%X..0x%X (%d bytes, sector %d..%d) zero-sectors %d magics %s' % (a, b, b - a, a // 2048, b // 2048, zero, dict(c)))
