"""The cars that are on the disc without a GENERIC_CAR row: are their parts, names and models all there?

Usage: py -3 -I tools/specdb_hidden.py <iso>
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from specdb import DB  # noqa: E402

# the table numbers in the parts lists (the game's D_006234B0)
TABLES = {3: 'BRAKE', 4: 'BRAKECONTROLLER', 12: 'ENGINE', 36: 'DEFAULT_PARTS'}


def main():
    db = DB(sys.argv[1])
    g = db.table('GENERIC_CAR')
    ids = {k: a for a, k in db.ids('GENERIC_CAR').items()}
    names = db.table('CAR_NAME_american')
    tables = {f[:-4]: set(db.table(f[:-4]).rows) for f in db.files if f.endswith('.dbt') and len(db.raw(f)) > 600}
    # each parts list entry is { key, table, stage, 0 }: which table a number is, from the cars that work
    parts = lambda k: [struct.unpack_from('<4I', d, 8 + 16 * i) for d in [db.raw('CARS/%016X' % k)] for i in range(struct.unpack_from('<I', d)[0])]
    used = {}
    for k in g.order:
        for p in parts(k):
            used.setdefault(p[1], set()).add(p[0])
    number = {n: [t for t in tables if u <= tables[t]] for n, u in used.items()}
    print({n: t for n, t in sorted(number.items())})
    for k in names.order:
        if k in g.rows:
            continue
        missing = [(p[0], p[1]) for p in parts(k) if number.get(p[1]) and not any(p[0] in tables[t] for t in number[p[1]])]
        print(k, ids.get(k), len(parts(k)), 'missing', missing[:6], 'variations', k in tables['CAR_VARIATION_american'])


if __name__ == '__main__':
    main()
