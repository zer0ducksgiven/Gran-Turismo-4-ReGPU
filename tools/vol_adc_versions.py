"""Histogram of the ADCH header (magic + 3-digit version) of every Adhoc script in a GT4.VOL (decompressing C5 entries).

usage: py -3 -I tools/vol_adc_versions.py ISO_or_VOL
"""
import sys, collections
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vol_ls as v
f = open(sys.argv[1], 'rb'); base, _ = v.locate_vol(f); toc = v.read_toc(f, base)
c = collections.Counter(); ex = {}
for p, k, s, nb, x in v.walk(toc):
    if k == 1 or not nb or not p.endswith('.adc'): continue
    d = v.extract(f, base, toc, p, False)
    key = d[:8] if d[:4] == b'ADCH' else ('non-ADCH ' + d[:4].hex()).encode()
    c[key] += 1; ex.setdefault(key, p)
for k, n in c.items(): print(n, k, ex[k])
