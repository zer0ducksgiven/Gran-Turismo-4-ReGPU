"""GT4's car and event tables (specdb/GT4_US2560 in GT4.VOL): read from the user's own disc image.

  py -3 -I tools/specdb.py ISO info                  tables, rows, row sizes
  py -3 -I tools/specdb.py ISO row TABLE NAME|KEY    one row as hex
  py -3 -I tools/specdb.py ISO dump TABLE            every row

.dbt (func_004490F8, func_00449440, func_00449600): "GTDB", u16 flags (bit 0 packed), u16, count, row size, {key, offset}
sorted by key; packed rows are Huffman coded, then a copy or a masked change of one of the shared rows.
.idi (func_00449A20, func_00449AF8): "GTID", count, 0, table, {offset, key} sorted by name (length first).
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vspec_disc import Vol

DIR = 'specdb/GT4_US2560/'


class Table:
    def __init__(s, d):
        assert d[:4] == b'GTDB'
        s.flags, s.kind, n, s.size = struct.unpack_from('<HHII', d, 4)
        ent = [struct.unpack_from('<II', d, 16 + 8 * i) for i in range(n)]
        p = 16 + 8 * n
        s.rows = {}
        s.order = [k for k, _ in ent]
        if not s.flags & 1:
            for k, o in ent:
                s.rows[k] = d[p + o:p + o + s.size]
            return
        isize, nlong = struct.unpack_from('<II', d, p)
        short = d[p + 8:p + 0x208]
        long_ = {}
        for i in range(nlong):
            b0, b1, _, _, w = struct.unpack_from('<4BI', d, p + 0x208 + 8 * i)
            long_[b0, w] = b1
        q = p + isize
        base = q + struct.unpack_from('<I', d, q)[0]
        s.shared = d[q + 8:base]
        for k, o in ent:
            s.rows.setdefault(k, s.row(d, base + o, short, long_, s.shared))

    def row(s, d, at, short, long_, shared):
        n, at, bit, b = d[at], at + 1, 0, bytearray()
        for _ in range(n):
            v = int.from_bytes(d[at + bit // 8:at + bit // 8 + 5], 'little') >> bit % 8 & 0xFFFFFFFF
            val, ln = short[2 * (v & 255)], short[2 * (v & 255) + 1]
            if not ln:
                ln = next(x for x in range(9, 33) if (x, v & (1 << x) - 1) in long_)
                val = long_[ln, v & (1 << ln) - 1]
            b.append(val)
            bit += ln
        tag, i = b[0] >> 6, b[0] & 63
        if tag == 1:
            return bytes(b[1:1 + s.size])
        r = bytearray(shared[s.size * i:s.size * (i + 1)])
        if tag == 2:
            q = 1 + (s.size + 7) // 8
            for j in range(s.size):
                if b[1 + j // 8] >> j % 8 & 1:
                    r[j] = b[q]
                    q += 1
        return bytes(r)


def ids(d):
    """{name: key}"""
    assert d[:4] == b'GTID'
    n = struct.unpack_from('<I', d, 4)[0]
    b = 16 + 8 * n
    r = {}
    for i in range(n):
        o, k = struct.unpack_from('<II', d, 16 + 8 * i)
        ln = struct.unpack_from('<H', d, b + o)[0]
        r[d[b + o + 2:b + o + 1 + ln].decode('latin1')] = k
    return r


class DB:
    def __init__(s, iso):
        s.vol = Vol(iso)
        s.files = {k[len(DIR):]: v for k, v in s.vol.ls().items() if k.startswith(DIR)}

    def raw(s, name): return s.vol.get(s.files[name])
    def table(s, name): return Table(s.raw(name + '.dbt'))
    def ids(s, name): return ids(s.raw(name + '.idi'))


def main():
    db, cmd = DB(sys.argv[1]), sys.argv[2]
    if cmd == 'info':
        for f in sorted(db.files):
            if f.endswith('.dbt') and len(db.raw(f)) > 600:
                t = db.table(f[:-4])
                print(f'{f[:-4]:24} rows {len(t.order):5}  size {t.size:4}  flags {t.flags}  bad {sum(len(r) != t.size for r in t.rows.values())}')
    else:
        t = db.table(sys.argv[3])
        n = db.ids(sys.argv[3]) if sys.argv[3] + '.idi' in db.files else {}
        back = {k: a for a, k in n.items()}
        want = t.order if cmd == 'dump' else [n[sys.argv[4]] if sys.argv[4] in n else int(sys.argv[4], 0)]
        for k in want:
            print(f'{k:6} {back.get(k, ""):28} {t.rows[k].hex(" ", 4)}')


if __name__ == '__main__':
    main()
