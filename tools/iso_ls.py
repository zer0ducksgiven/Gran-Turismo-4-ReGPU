"""List an ISO9660 image's files: lba, size, path.

usage: py -3 -I tools/iso_ls.py <image.iso> [--extract PATH OUT]
"""
import sys, struct

def walk(f, lba, size, prefix, out):
    f.seek(lba * 2048); data = f.read(size)
    p = 0
    while p < len(data):
        n = data[p]
        if n == 0:
            p = (p // 2048 + 1) * 2048; continue
        rec = data[p:p + n]
        elba = struct.unpack_from('<I', rec, 2)[0]
        esize = struct.unpack_from('<I', rec, 10)[0]
        flags = rec[25]; nl = rec[32]; name = rec[33:33 + nl]
        p += n
        if name in (b'\0', b'\1'): continue
        nm = name.decode('latin-1').split(';')[0]
        path = prefix + '/' + nm
        if flags & 2: walk(f, elba, esize, path, out)
        else: out.append((elba, esize, path))

def listing(path):
    f = open(path, 'rb'); f.seek(16 * 2048); pvd = f.read(2048)
    assert pvd[1:6] == b'CD001'
    root = pvd[156:156 + 34]
    out = []
    walk(f, struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0], '', out)
    return f, out

if __name__ == '__main__':
    f, out = listing(sys.argv[1])
    if len(sys.argv) > 2 and sys.argv[2] == '--extract':
        want, dst = sys.argv[3], sys.argv[4]
        lba, size, _ = next(e for e in out if e[2].lower().lstrip('/') == want.lower().lstrip('/'))
        f.seek(lba * 2048); open(dst, 'wb').write(f.read(size))
        print('extracted', want, size)
    else:
        for lba, size, path in sorted(out):
            print('%8d %12d  %s' % (lba, size, path))
