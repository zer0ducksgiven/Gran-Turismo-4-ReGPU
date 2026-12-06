"""Collect compiled Adhoc scripts (.adc) from retail / beta / Spec II into folders.

usage: py -3 -I tools/adc_collect.py RETAIL_ISO BETA_ISO SPECII_ISO OUTDIR
Retail/beta: every *.adc in TOC0 (raw bytes for retail, inflated for beta), written under OUTDIR/<tag>/<vol path with / -> __>.
Spec II: every C5 blob in the TOC2 tail (VOL sectors 1355135..1677504, sector-aligned) that inflates to 'ADCH'; named s<sector>.adc.
"""
import sys, os, struct, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vol_ls as v

def toc0(iso, tag, out):
    f = open(iso, 'rb'); base, _ = v.locate_vol(f); toc = v.read_toc(f, base)
    n = 0
    for p, k, s, nb, x in v.walk(toc):
        if k == 1 or not nb or not p.endswith('.adc'): continue
        d = v.extract(f, base, toc, p, False)
        open(os.path.join(out, tag, p.replace('/', '__')), 'wb').write(d); n += 1
    print(tag, n)

def tail(iso, out):
    f = open(iso, 'rb'); base, size = v.locate_vol(f)
    n = 0
    for sec in range(1355135, 1677505):
        f.seek(base + sec * 2048); h = f.read(8)
        if h[:4] != v.C5_MAGIC: continue
        want = (-struct.unpack_from('<i', h, 4)[0]) & 0xFFFFFFFF
        if want > 64 << 20: continue
        f.seek(base + sec * 2048); d = f.read(want + 4096)
        try:
            o = zlib.decompressobj(-15).decompress(d[8:])
        except zlib.error:
            continue
        if o[:4] == b'ADCH':
            open(os.path.join(out, 'specii', 's%d.adc' % sec), 'wb').write(o); n += 1
    print('specii', n)

r, b, s, out = sys.argv[1:5]
toc0(r, 'retail', out); toc0(b, 'beta', out); tail(s, out)
