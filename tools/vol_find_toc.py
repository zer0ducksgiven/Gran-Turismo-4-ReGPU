"""Scan a GT4.VOL (inside an ISO or bare) for sector-aligned VOL TOC magic 0xACB990AD and print where each is.

usage: py -3 -I tools/vol_find_toc.py ISO_or_VOL
"""
import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vol_ls as v
f = open(sys.argv[1], 'rb'); base, size = v.locate_vol(f)
print('VOL base 0x%X size %d (%d sectors)' % (base, size, size // 2048))
f.seek(base); sec = 0; M = struct.pack('<I', v.MAGIC)
while sec * 2048 < size:
    blk = f.read(2048 * 512)
    if not blk: break
    for i in range(0, len(blk), 2048):
        if blk[i:i + 4] == M:
            print('TOC magic at sector %d (VOL offset 0x%X) toc bytes %d' % (sec + i // 2048, (sec + i // 2048) * 2048, struct.unpack_from('<I', blk, i + 8)[0]))
    sec += len(blk) // 2048
