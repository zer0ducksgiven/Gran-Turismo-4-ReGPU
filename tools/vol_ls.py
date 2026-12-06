"""GT4.VOL table-of-contents reader (list / diff / extract), reading the VOL straight out of an ISO.

Format (see src/host/boot_screen.cpp): header { u32 0xACB990AD, u16 2, u16 2, u32 toc bytes, u32 names at,
u32 names bytes }, root directory at 0x14. Directory { u32 name|1<<24, u32 n, u32 parent, n-1 child offsets };
file { u32 name|2<<24, u32 sector (from VOL start), u32 bytes, u32 ?}. Names are bitwise NOT, ended by 0xFF.
A file starting C5 EE F7 FF is raw-deflated: { magic, u32 -size, deflate }.

usage:
  py -3 -I tools/vol_ls.py ls  ISO [--hash] [--deep] [--out FILE]   list entries (path off size comp usize [md5 of raw bytes])
  py -3 -I tools/vol_ls.py diff LISTING_A LISTING_B [--out FILE]   diff two listings produced with --hash
  py -3 -I tools/vol_ls.py extract ISO VOLPATH OUT [--raw]   write entry (decompressed unless --raw)
  --toc SECTOR selects the TOC (default 0 = boot TOC; the game's real one is at VOL sector 8887).
  ISO may also be a bare GT4.VOL file.
"""
import sys, struct, zlib, hashlib, os, collections

MAGIC = 0xACB990AD
C5_MAGIC = bytes([0xC5, 0xEE, 0xF7, 0xFF])


def locate_vol(f):
    """Return (base byte offset, size) of GT4.VOL inside an ISO9660 image, or (0, filesize) for a bare VOL."""
    f.seek(0)
    if struct.unpack('<I', f.read(4))[0] == MAGIC:
        f.seek(0, 2)
        return 0, f.tell()
    f.seek(16 * 2048)
    pvd = f.read(2048)
    assert pvd[1:6] == b'CD001', 'not an ISO9660 image'
    root = pvd[156:190]
    lba, size = struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0]
    f.seek(lba * 2048)
    data = f.read(size)
    p = 0
    while p < len(data):
        n = data[p]
        if n == 0:
            p = (p // 2048 + 1) * 2048
            continue
        rec = data[p:p + n]
        p += n
        nm = rec[33:33 + rec[32]].decode('latin-1').split(';')[0]
        if nm.upper() == 'GT4.VOL':
            return struct.unpack_from('<I', rec, 2)[0] * 2048, struct.unpack_from('<I', rec, 10)[0]
    raise SystemExit('GT4.VOL not found in image root')


def read_toc(f, base, toc_sector=0):
    base += toc_sector * 2048  # TOC position only; file sectors stay relative to the VOL start
    f.seek(base)
    head = f.read(0x14)
    if struct.unpack_from('<I', head)[0] != MAGIC:
        raise SystemExit('bad VOL magic')
    toc_bytes = struct.unpack_from('<I', head, 8)[0]
    f.seek(base)
    return f.read(toc_bytes)


def name_at(toc, at):
    out = bytearray()
    while at < len(toc):
        c = (~toc[at]) & 0xFF
        if c == 0:
            break
        out.append(c)
        at += 1
    return out.decode('latin-1')


def walk(toc):
    """Yield (path, kind, sector, bytes, extra) for every entry; directories have kind 1."""
    w = lambda a: struct.unpack_from('<I', toc, a)[0] if a + 4 <= len(toc) else 0
    seen = set()

    def rec(dir_off, prefix):
        if dir_off in seen:
            return
        seen.add(dir_off)
        n = w(dir_off + 4)
        for i in range(n - 1):
            ch = w(dir_off + 12 + 4 * i)
            if not ch:
                continue
            word = w(ch)
            kind = word >> 24
            nm = name_at(toc, word & 0xFFFFFF)
            path = prefix + nm
            if kind == 1:
                yield (path + '/', 1, 0, 0, 0)
                yield from rec(ch, path + '/')
            else:
                yield (path, kind, w(ch + 4), w(ch + 8), w(ch + 12))
    yield from rec(0x14, '')


def comp_info(f, base, sector, nbytes):
    f.seek(base + sector * 2048)
    h = f.read(min(8, nbytes))
    if len(h) >= 8 and struct.unpack_from('<I', h)[0] == 0xFFF7EEC5:
        return 'C5', (-struct.unpack_from('<i', h, 4)[0]) & 0xFFFFFFFF
    return '-', nbytes


def md5_range(f, off, n):
    h = hashlib.md5()
    f.seek(off)
    while n > 0:
        b = f.read(min(n, 1 << 22))
        if not b:
            break
        h.update(b)
        n -= len(b)
    return h.hexdigest()


def deep_info(f, base, sec, nb, extra=0):
    """(status, decompressed size, payload magic, md5 of payload) for an entry; non-C5 entries use the raw bytes."""
    f.seek(base + sec * 2048)
    d = f.read(nb) if nb <= (256 << 20) else f.read(4096)
    if d[:4] == C5_MAGIC and 8 < extra <= (256 << 20) and extra != len(d):
        f.seek(base + sec * 2048)
        d = f.read(extra)  # TOC word 3 of a C5 entry = compressed size incl. the 8 byte header (beta: 254 of 286 entries)
    st = 'raw'
    if len(d) >= 8 and struct.unpack_from('<I', d)[0] == 0xFFF7EEC5:
        want = (-struct.unpack_from('<i', d, 4)[0]) & 0xFFFFFFFF
        z = zlib.decompressobj(-15)
        try:
            d = z.decompress(d[8:])
            st = 'ok' if (z.eof and len(d) == want) else ('eof-size-mismatch' if z.eof else 'truncated')
        except zlib.error:
            st, d = 'zerr', b''
    mg = d[:4]
    mg = mg.decode('latin-1') if mg and all(32 <= c < 127 for c in mg) else mg.hex()
    return st, len(d), mg, hashlib.md5(d).hexdigest() if nb <= (256 << 20) else ''


def entries(path, do_hash, deep=False, toc_sector=0):
    f = open(path, 'rb')
    base, size = locate_vol(f)
    toc = read_toc(f, base, toc_sector)
    rows = []
    for p, kind, sec, nb, extra in walk(toc):
        if kind == 1:
            continue
        c, us = comp_info(f, base, sec, nb) if nb else ('-', 0)
        h = md5_range(f, base + sec * 2048, nb) if do_hash else ''
        row = (p, sec * 2048, nb, c, us, h)
        if deep:
            row += deep_info(f, base, sec, nb, extra) if nb else ('empty', 0, '', '')
        rows.append(row)
    return f, base, rows


def extract(f, base, toc, vpath, raw):
    for p, kind, sec, nb, _ in walk(toc):
        if p == vpath and kind != 1:
            f.seek(base + sec * 2048)
            data = f.read(nb)
            if data[:4] == C5_MAGIC and 8 < _ <= (256 << 20) and _ != nb:
                f.seek(base + sec * 2048)
                data = f.read(_)
            raw_hdr = data[:8]
            if not raw and nb >= 8 and struct.unpack_from('<I', data)[0] == 0xFFF7EEC5:
                z = zlib.decompressobj(-15)
                data = z.decompress(data[8:])
                want = (-struct.unpack_from('<i', raw_hdr, 4)[0]) & 0xFFFFFFFF
                if not z.eof or len(data) != want:
                    sys.stderr.write('warning: %s: C5 stream not fully understood (eof=%s, got %d, header says %d)\n' % (vpath, z.eof, len(data), want))
            return data
    raise SystemExit('no such entry: ' + vpath)


def parse_listing(path):
    d = collections.OrderedDict()
    for line in open(path, encoding='latin-1'):
        if line.startswith('#') or not line.strip():
            continue
        t = line.rstrip('\n').split('\t')
        p, off, nb, c, us, h = t[:6]
        d[p] = (int(off), int(nb), c, int(us), h) + tuple(t[6:])
    return d


def main():
    a = sys.argv[1:]
    out = None
    if '--out' in a:
        i = a.index('--out')
        out = a[i + 1]
        del a[i:i + 2]
    toc_sector = 0
    if '--toc' in a:
        i = a.index('--toc')
        toc_sector = int(a[i + 1])
        del a[i:i + 2]
    sink = open(out, 'w', encoding='latin-1', newline='\n') if out else sys.stdout
    if a[0] == 'ls':
        f, base, rows = entries(a[1], '--hash' in a, '--deep' in a, toc_sector)
        print('# VOL base=0x%X entries=%d\n# path\toffset\tbytes\tcomp\tusize\tmd5[	status	dsize	magic	dmd5 with --deep]' % (base, len(rows)), file=sink)
        for r in rows:
            print('\t'.join(str(x) for x in r), file=sink)
    elif a[0] == 'diff':
        A, B = parse_listing(a[1]), parse_listing(a[2])
        new = [p for p in B if p not in A]
        gone = [p for p in A if p not in B]
        changed = [p for p in A if p in B and A[p][4] != B[p][4]]
        # content change: decompressed md5 (field 8) when listings were made with --deep, else raw md5
        def content(r): return r[8] if len(r) > 8 and r[8] else r[4]
        really = [p for p in changed if content(A[p]) != content(B[p])]
        same = len(A) - len(gone) - len(changed)
        print('# raw-bytes changed=%d, of which decompressed/content changed=%d (rest = only re-compressed or re-packed)' % (len(changed), len(really)), file=sink)
        print('# A=%d entries, B=%d entries; identical=%d changed=%d new=%d removed=%d' % (len(A), len(B), same, len(changed), len(new), len(gone)), file=sink)
        for p in new:
            print('NEW\t%s\t%d\t%s' % (p, B[p][1], B[p][2]), file=sink)
        for p in gone:
            print('DEL\t%s\t%d\t%s' % (p, A[p][1], A[p][2]), file=sink)
        for p in changed:
            print(('CHG' if p in really else 'RECOMP') + '\t%s\t%d->%d\t%s->%s' % (p, A[p][1], B[p][1], A[p][2], B[p][2]), file=sink)
    elif a[0] == 'extract':
        f = open(a[1], 'rb')
        base, _ = locate_vol(f)
        data = extract(f, base, read_toc(f, base, toc_sector), a[2], '--raw' in a)
        open(a[3], 'wb').write(data)
        print('wrote', len(data), 'bytes')
    else:
        print(__doc__)


if __name__ == '__main__':
    main()
