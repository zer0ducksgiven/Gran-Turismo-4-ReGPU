"""The ids of a Spec II v1.10 save in Z-tune: writes launcher/GT4Launcher/Data/specii_save_map.tsv, which both
converters read (tools/specii_save.py, launcher/GT4Launcher/SpecIISave.cs).

  py -3 -I tools/specii_save_map.py RETAIL_ISO SPECII_ISO OUT

Everything comes from the two discs (their car and event tables and two of their scripts) and from Z-tune's own lists in
src/hal (the rows it adds to the tables: vspec.cpp, vspec_hidden.h, vspec_super.h, vspec_script.cpp). Z-tune is taken with
Vspec on and the Spec II image set. Run it again when one of those lists changes; it stops at anything it does not expect.
"""
import collections, os, re, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import adc_dump, specdb, vspec_disc

HAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'hal')
RETAIL_DIR, SPECII_DIR = 'specdb/GT4_US2560/', 'specdb/GT4_PREMIUM_US2560/'
# table numbers of the 64-bit ids, table << 32 | row key (retail D_006234B0, the same list in Spec II's program)
TABLES = ('GENERIC_CAR BRAKE BRAKECONTROLLER SUSPENSION ASCC TCSC CHASSIS RACINGMODIFY LIGHTWEIGHT STEER DRIVETRAIN GEAR '
          'ENGINE NATUNE TURBINEKIT PORTPOLISH ENGINEBALANCE DISPLACEMENT COMPUTER INTERCOOLER MUFFLER CLUTCH FLYWHEEL '
          'PROPELLERSHAFT LSD FRONTTIRE REARTIRE NOS SUPERCHARGER WHEEL WING TIRESIZE TIRECOMPOUND TIREFORCEVOL COURSE '
          'RACE DEFAULT_PARTS DEFAULT_PARAM ENEMY_CARS').split()
NUMBER = {t: i for i, t in enumerate(TABLES)}
PART_TABLES = TABLES[1:34]
NO_RACE = 0xFFFFFFF0  # a RACE key neither disc has: a diary entry keeps its day, with no name


# ---------------------------------------------------------------- the discs

class Vol(vspec_disc.Vol):
    """GT4.VOL's volume, at its page in the file: retail's or Spec II's (the constructor of vspec_disc.Vol, with the page)"""
    def __init__(s, path):
        f = s.f = open(path, 'rb')
        start = vspec_disc.iso_vol(f)
        for page in (0x2159, 8887):
            s.c = start + page * vspec_disc.P
            f.seek(s.c)
            h = f.read(0x40000)
            if struct.unpack_from('<I', h)[0] == 0xACB990AD:
                break
        else:
            sys.exit(path + ': no volume of GT4 or Spec II')
        U = lambda o: struct.unpack_from('<I', h, o)[0]
        s.base = s.c + U(12) * vspec_disc.P
        n = U(16) >> 16
        s.pages = []
        at = [U(0x40 + 4 * i) ^ ((i + 1) * 0x14AC327A & 0xFFFFFFFF) for i in range(n + 1)]
        for i in range(n):
            packed = h[at[i]:at[i + 1]] if at[i + 1] < len(h) else s.rd(s.c + at[i], at[i + 1] - at[i])
            x = bytes(b ^ 0x55 for b in zlib.decompressobj(-15).decompress(packed))
            if x[:2] == b'\0\0':
                s.pages.append(x)
        s.files = s.ls()

    def read(s, path): return s.get(s.files[path])


class Disc:
    def __init__(s, path, directory):
        s.vol, s.dir = Vol(path), directory
        assert directory + 'GENERIC_CAR.idi' in s.vol.files, '%s: no %s (the images in the wrong order?)' % (path, directory)
        s._ids, s._tables = {}, {}

    def raw(s, name): return s.vol.read(s.dir + name)

    def ids(s, table):
        """{label: row key} (.idi)"""
        if table not in s._ids:
            path = s.dir + table + '.idi'
            s._ids[table] = specdb.ids(s.vol.read(path)) if path in s.vol.files else {}
        return s._ids[table]

    def table(s, table):
        """the .dbt: rows by key, the keys in order"""
        if table not in s._tables:
            s._tables[table] = specdb.Table(s.raw(table + '.dbt'))
        return s._tables[table]

    def list_rows(s, table):
        """a .dbt with several rows a key (VARIATION: one a paint): [(key, row)]"""
        d = s.raw(table + '.dbt')
        assert d[:4] == b'GTDB'
        flags, _, n, size = struct.unpack_from('<HHII', d, 4)
        ent = [struct.unpack_from('<II', d, 16 + 8 * i) for i in range(n)]
        p = 16 + 8 * n
        if not flags & 1:
            return [(k, d[p + o:p + o + size]) for k, o in ent]
        t = specdb.Table.__new__(specdb.Table)
        t.size = size
        isize, nlong = struct.unpack_from('<II', d, p)
        short, long_ = d[p + 8:p + 0x208], {}
        for i in range(nlong):
            b0, b1, _, _, w = struct.unpack_from('<4BI', d, p + 0x208 + 8 * i)
            long_[b0, w] = b1
        q = p + isize
        base = q + struct.unpack_from('<I', d, q)[0]
        return [(k, t.row(d, base + o, short, long_, d[q + 8:base])) for k, o in ent]

    def texts(s, name):
        """a text file (GTST): count at +4, offsets at +16, each a u16 length and the text"""
        d = s.raw(name)
        assert d[:4] == b'GTST'
        n = struct.unpack_from('<I', d, 4)[0]
        base, out = 16 + 4 * n, []
        for i in range(n):
            at = base + struct.unpack_from('<I', d, 16 + 4 * i)[0]
            size = struct.unpack_from('<H', d, at)[0]
            out.append(d[at + 2:at + 2 + size].split(b'\0')[0].decode('latin-1'))
        return out

    def rtext(s, path):
        """a menu text file (RT03): {group: {key: text}}"""
        d = s.vol.read(path)
        assert d[:4] == b'RT03', path
        u = lambda o: struct.unpack_from('<I', d, o)[0]
        text = lambda o: d[o:d.index(b'\0', o)].decode('utf-8')
        return {text(u(16 + 16 * i)): {text(u(u(24 + 16 * i) + 8 * k)): text(u(u(24 + 16 * i) + 8 * k + 4)) for k in range(u(20 + 16 * i))}
                for i in range(u(12))}

    def car_names(s):
        """{label: the name a player sees, maker and model} of every car (CAR_NAME_american +0: the text's number)"""
        text, rows = s.texts('american_StrDB.sdb'), s.table('CAR_NAME_american').rows
        return {n: one_line(text[struct.unpack_from('<I', rows[k])[0]].encode('latin-1').decode('utf-8'))
                for n, k in s.ids('GENERIC_CAR').items()}

    def lists(s, path, module):
        """{name: [strings]} of one module's static lists in a compiled script"""
        _, code, end = adc_dump.parse(s.vol.read(path))
        out = {}
        for part in adc_dump.walk(code):
            here, inst = None, part.insts
            for i, (_, _, op, args, _) in enumerate(inst):
                if op == 'ModuleDefine':
                    here = args[0][-1]
                if op != 'StaticDefine' or here != module or not args[0].endswith('_carlist'):
                    continue
                j, values = i + 1, []
                if inst[j][2] in ('VariablePush', 'VariableLoad'):
                    j += 1
                while inst[j][2] == 'StringConst':
                    values.append(inst[j][3][0])
                    j += 1
                if inst[j][2] == 'ArrayPush':
                    assert inst[j][3][0] == len(values) and args[0] not in out, (path, module, args[0])
                    out[args[0]] = values
        return out


def one_line(text):
    return ' '.join(text.split())


# ---------------------------------------------------------------- Z-tune's tables

def new_key(name):
    """hal::VspecNewKey (vspec.cpp): the key of a row Z-tune adds"""
    k = 0x40000000
    for c in name.encode():
        k = ((k ^ c) * 16777619) & 0xFFFFFFFF
    return 0x40000000 | (k & 0x0FFFFFFF)


def source(name):
    with open(os.path.join(HAL, name), encoding='utf-8') as f:
        return f.read()


def block(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


def read_ztune_lists():
    z = type('Lists', (), {})()
    cpp, hidden, sup = source('vspec.cpp'), source('vspec_hidden.h'), source('vspec_super.h')
    strings = lambda text: re.findall(r'"([^"]*)"', text)
    z.imported = strings(block(cpp, 'kSpecIICars[] =', '};'))
    z.car_tables = strings(block(cpp, 'kSpecIICarTables[] =', '};'))
    z.series = [a for a, _ in re.findall(r'\{ "([^"]+)", "([^"]+)" \}', block(cpp, 'kSpecIISeries[] =', '};'))]
    z.course = (re.search(r'kSpecIICourse\[\] = "([^"]+)"', cpp)[1], int(re.search(r'kSpecIICourseKey = (\d+)', cpp)[1]))
    assert len(z.imported) == 10 and len(z.series) == 21
    pairs = lambda name: re.findall(r'\{ "([^"]+)", "([^"]+)"', block(sup, name + '[] =', '};'))
    first = lambda name: re.findall(r'\{ "([^"]+)", \d+', block(sup, name + '[] =', '};'))
    z.superchargers, z.turbos = pairs('kSuperchargers'), pairs('kTurboKits')
    z.new_close, z.close, z.na = first('kNewCloseGears'), first('kCloseGears'), first('kNaTunes')
    z.awd = strings(block(sup, 'kAwdSwaps[] =', '};'))
    z.tune_slots = [(int(a), b) for a, b in re.findall(r'\{ (\d+), "([A-Z]+)" \}', block(cpp, 'kTuneSlots[] =', '};'))]
    assert len(z.tune_slots) == 12
    assert z.superchargers and z.turbos and z.new_close and z.close and z.na and z.awd
    # the slips gt4_vspec_car_name puts right in every name on screen
    z.slips = re.findall(r'\{ "([^"]*)", "([^"]*)" \}', block(cpp, 'kSlips[][2] =', ';'))
    assert len(z.slips) >= 8
    # the hidden cars' rows: TABLE +name from other @offset:type=value
    z.hidden_rows = []
    for line in block(hidden, 'kHiddenTables[] = R"(', ')";').splitlines()[1:]:
        w = line.split()
        if not w or w[0].startswith('#'):
            continue
        assert len(w) >= 4 and w[1].startswith('+') and w[2] == 'from', line
        sets = [re.fullmatch(r'@(0x[0-9A-Fa-f]+):(u8|u16|u32)=(\w+)', x) for x in w[4:]]
        z.hidden_rows.append((w[0], w[1][1:], w[3], [(int(m[1], 0), {'u8': 1, 'u16': 2, 'u32': 4}[m[2]], int(m[3], 0)) for m in sets]))
    # and their paints: { label, model, name, { { number, name, colour }, ... } }
    z.hidden_paints = {}
    cars = block(hidden, 'kHiddenCars = {', '\n};')
    z.hidden_names = {}
    for car in re.split(r'\n    \{ "', cars)[1:]:
        label, model = car.split('"')[0], car.split('"')[2]
        z.hidden_names[label] = car.split('"')[4]
        z.hidden_paints[label] = (model, {int(n): (name, int(c, 16)) for n, name, c in re.findall(r'\{ (\d+), "([^"]*)", 0x([0-9A-Fa-f]+) \}', car)})
    return z


def shown_name(name, slips):
    """a car's name as Z-tune draws it: gt4_vspec_car_name's rules (vspec.cpp), and the game's ` as the apostrophe it shows"""
    s = ''
    for c in name:
        gap = not s or s[-1] == ' '
        if c == ' ' and gap:
            continue
        if not gap and (c == '`' or (c == '(' and s[-1].isascii() and s[-1].isalnum())):
            s += ' '
        s += c
    maker = s.find(' ')
    if maker >= 0 and s[maker + 1:2 * maker + 1].lower() == s[:maker].lower():
        if s[2 * maker + 1:2 * maker + 2] in (' ', '') or len(s) <= 2:   # "Subaru SUBARU 360"
            s = s[:maker] + s[2 * maker + 1:]
        else:                                                           # "Mazda Mazda6"
            s = s[maker + 1:]
    for slip, right in slips:
        s = s.replace(slip, right, 1)
    return s.replace('`', "'")


def car_of(name, cars):
    """the car label inside a part's name (the longest), or None"""
    found = [c for c in cars if re.search(r'(?:^|_)%s(?:_|$)' % re.escape(c), name)]
    return max(found, key=len) if found else None


class ZTune:
    """names[table] = {label: key} as vspec.cpp's Get() makes them, with Vspec on and the Spec II image set (image False:
    without the image and its cache)"""
    def __init__(s, retail, specii, z, image=True):
        s.z, s.names, s.sets, s.from_image = z, {}, {}, set()
        for t, name, src, sets in z.hidden_rows:  # (parsed with Vspec off too)
            assert s.add(retail, t, name, src), ('hidden row', t, name, src)
            s.sets[t, name] = (src, sets)
        # Spec II's turbo kits, AWD conversions and superchargers for the disc's cars (SpecIIPartsMade), under Z-tune's keys
        disc_cars = retail.ids('GENERIC_CAR')
        theirs = {}
        for t in ('TURBINEKIT', 'DRIVETRAIN', 'SUPERCHARGER') if image else ():
            for name, key in specii.ids(t).items():
                if name not in retail.ids(t) and len(name) >= 6 and name[2] == '_' and name[-2] == '_' and name[3:-2] in disc_cars and key in specii.table(t).rows:
                    theirs[name] = t
        for car, frm in z.superchargers:
            if 'sc_%s_b' % car not in theirs:
                s.add(retail, 'SUPERCHARGER', 'sc_%s_b' % car, 'sc_%s_b' % frm)
        for car, frm in z.turbos:
            if 'tk_%s_b' % car not in theirs:
                for stage in 'bcd':
                    s.add(retail, 'TURBINEKIT', 'tk_%s_%s' % (car, stage), 'tk_%s_%s' % (frm, stage))
        for car in z.new_close:
            s.add(retail, 'GEAR', 'ge_%s_b' % car, 'ge_%s_a' % car)
        for car in z.close:
            s.add(retail, 'GEAR', 'ge_%s_c' % car, 'ge_%s_b' % car)
        for car in z.na:
            s.add(retail, 'NATUNE', 'nt_%s_d' % car, 'nt_%s_c' % car)
        for car in z.awd:
            if 'dt_%s_b' % car not in theirs:
                s.add(retail, 'DRIVETRAIN', 'dt_%s_b' % car, 'dt_%s_a' % car)
        for name, t in theirs.items():
            s.table(retail, t)[name] = new_key(name)
            s.from_image.add((t, name))
        if not image:
            return
        s.table(retail, 'COURSE')[z.course[0]] = z.course[1]
        # the 10 cars Z-tune imports (SpecIICars): their rows with Spec II's keys, where the disc has neither name nor key
        for t in z.car_tables:
            disc = retail.ids(t)
            keys = set(disc.values())
            for name, key in specii.ids(t).items():
                car = car_of(name, z.imported)
                if car and name not in disc and key not in keys and key in specii.table(t).rows:
                    s.table(retail, t)[name] = key
                    s.from_image.add((t, name))
        # and the tyre sizes and compounds Spec II added, every one the disc has not (the same function)
        for t in ('TIRESIZE', 'TIRECOMPOUND'):
            disc = retail.ids(t)
            keys = set(disc.values())
            for name, key in specii.ids(t).items():
                if name not in disc and key not in keys and key in specii.table(t).rows:
                    s.table(retail, t)[name] = key
                    s.from_image.add((t, name))
        for t, names in s.names.items():
            assert len(set(names.values())) == len(names), ('two rows of one key', t)

    def table(s, retail, t):
        if t not in s.names:
            s.names[t] = dict(retail.ids(t))
        return s.names[t]

    def add(s, retail, t, name, src):
        names = s.table(retail, t)
        if src not in names or name in names:
            return False
        names[name] = new_key(name)
        return True

    def ids(s, retail, t): return s.names.get(t) or retail.ids(t)

    def row(s, retail, specii, t, name):
        """the row's bytes: the disc's, a hidden car's copy with its fields set, or an imported car's (Spec II's)"""
        if (t, name) in s.sets:
            src, sets = s.sets[t, name]
            row = bytearray(s.row(retail, specii, t, src))
            for at, size, value in sets:
                row[at:at + size] = value.to_bytes(size, 'little')
            return bytes(row)
        if name in retail.ids(t):
            return retail.table(t).rows[retail.ids(t)[name]]
        assert (t, name) in s.from_image, (t, name)
        return specii.table(t).rows[specii.ids(t)[name]]

    def stock(s, retail, specii, car):
        """{table number: row key} of a car's stock parts: GENERIC_CAR +0 is its DEFAULT_PARTS key, a row of {key, table}"""
        key = struct.unpack_from('<I', s.row(retail, specii, 'GENERIC_CAR', car))[0]
        name, = [n for n, k in s.ids(retail, 'DEFAULT_PARTS').items() if k == key]
        row = s.row(retail, specii, 'DEFAULT_PARTS', name)
        return {t: k for k, t in (struct.unpack_from('<II', row, o) for o in range(0, len(row) - 7, 8)) if k != 0xFFFFFFFF}


# ---------------------------------------------------------------- the map

class Out:
    def __init__(s): s.rows = collections.defaultdict(dict)

    def add(s, kind, frm, to, name='-'):
        assert frm not in s.rows[kind], (kind, frm)
        assert name and not set('\t\r\n') & set(str(frm) + str(to) + name)
        s.rows[kind][frm] = (to, name)

    def unique(s, kind, but=()):
        to = [v[0] for v in s.rows[kind].values() if v[0] not in but]
        assert len(set(to)) == len(to), ('two rows onto one', kind)


def number(v):
    """keys and ordinals in decimal, Z-tune's hashed keys and packed ids in hex"""
    return v if isinstance(v, str) else '0x%X' % v if v >= 0x10000 else str(v)


def cars(out, retail, specii, zt):
    z = zt.z
    theirs, disc, ours = specii.ids('GENERIC_CAR'), retail.ids('GENERIC_CAR'), zt.names['GENERIC_CAR']
    assert set(disc) <= set(theirs) and all(theirs[n] == k for n, k in disc.items()), 'a disc car with another key'
    assert set(theirs) <= set(ours), 'a Spec II car without a Z-tune row'
    hidden = sorted(n for n in theirs if n not in disc and n not in z.imported)
    assert len(hidden) == 12 and len(set(theirs) - set(disc)) == 22
    for n in hidden:
        assert ours[n] == new_key(n)
        out.add('car', theirs[n], ours[n], n)
    car_map = {k: ours[n] for n, k in theirs.items()}  # Spec II key: Z-tune key
    assert len(set(car_map.values())) == len(car_map), 'two cars onto one'
    # the name a player sees in Z-tune: GT4's for the disc's cars, Z-tune's own for the hidden ones, Spec II's for the ten
    name, on_disc = specii.car_names(), retail.car_names()
    assert len(name) == 744 and all(name.values()) and set(hidden) <= set(z.hidden_names)
    name.update(on_disc)
    name.update({n: z.hidden_names[n] for n in hidden})
    name = {n: shown_name(v, z.slips) for n, v in name.items()}
    for n, k in theirs.items():
        out.add('carname', k, 0, '%s %s' % (n, name[n]))
        if n in hidden:
            out.add('carname', ours[n], 0, '%s %s' % (n, name[n]))
    for n in z.imported:
        assert n not in disc and ours[n] == theirs[n]
        out.add('carneed', theirs[n], theirs[n], '%s %s' % (n, name[n]))
    # ENEMY_CARS ids (table 38) of rows the disc has not: the car the row is (its +0), as func_00447BB8 would look it up
    mine, rows, label = retail.ids('ENEMY_CARS'), specii.table('ENEMY_CARS').rows, {k: n for n, k in theirs.items()}
    assert all(specii.ids('ENEMY_CARS')[n] == k for n, k in mine.items() if n in specii.ids('ENEMY_CARS'))
    for n, k in specii.ids('ENEMY_CARS').items():
        if n not in mine:
            car = struct.unpack_from('<I', rows[k])[0]
            assert car in label, ('enemy row of no car', n)
            out.add('enemy', k, car_map[car], n)
    # and of the disc's rows: a diary entry of getting or selling a car names it by its GENERIC_CAR id
    for n, k in specii.ids('ENEMY_CARS').items():
        if n in mine:
            car = struct.unpack_from('<I', rows[k])[0]
            if car in label:
                out.add('diarycar', k, car_map[car], n)


def parts(out, retail, specii, zt):
    z = zt.z
    theirs_cars = specii.ids('GENERIC_CAR')
    sources = {name: src for t, name, src, _ in z.hidden_rows if t == 'GENERIC_CAR'}
    hidden = [n for n in theirs_cars if n not in retail.ids('GENERIC_CAR') and n not in z.imported]
    # the gearbox that is the disc's stock box under another name (the row's bytes are retail 3968's)
    special = {'ge_penzoil_gtr_99_d': 'ge_penzoil_gtr_99_a', 'ge_penzoil_gtr_99_b': 'ge_penzoil_gtr_99_a'}
    assert specii.table('GEAR').rows[specii.ids('GEAR')['ge_penzoil_gtr_99_d']] == retail.table('GEAR').rows[retail.ids('GEAR')['ge_penzoil_gtr_99_a']]
    dropped = []
    for table in PART_TABLES:
        theirs, ours, t = specii.ids(table), zt.ids(retail, table), NUMBER[table]
        if theirs and table not in ('TIRESIZE', 'TIRECOMPOUND', 'TIREFORCEVOL'):  # (those hold rows without a name)
            assert set(specii.table(table).rows) <= set(theirs.values()), ('rows without names', table)
        assert len(set(theirs.values())) == len(theirs), ('two names of one key', table)
        for name, key in theirs.items():
            car = car_of(name, hidden)
            to = special.get(name, name)
            if to not in ours and car:
                to = name.replace(car, sources[car])  # the hidden car's: its relative's
            if to not in ours:
                if table == 'WHEEL':
                    # (vspec.cpp adds a row only where there is a model: the disc's two files, or both in Spec II's image)
                    model = any(all('wheel/%s/%s' % (f, name) in d.vol.files for f in ('lod', 'menu')) for d in (retail, specii))
                    out.add('wheelonly' if model else 'wheelnone', key, 0, name)
                else:
                    out.add('partdrop', t << 32 | key, 0, name)
                    dropped.append((t, name))
                continue
            assert table != 'WHEEL' or ours[to] == key, ('wheel with another key', name)
            if ours[to] != key:
                out.add('part', t << 32 | key, t << 32 | ours[to], name)
    # every part id of a Spec II row now has a row here, or means the same row in Z-tune under the same number
    for table in PART_TABLES:
        t, label = NUMBER[table], {k: n for n, k in zt.ids(retail, table).items()}
        for name, key in specii.ids(table).items():
            packed = t << 32 | key
            if table == 'WHEEL':
                assert key in out.rows['wheelonly'] or key in out.rows['wheelnone'] or label[key] == name
            elif packed in out.rows['part']:
                assert out.rows['part'][packed][0] & 0xFFFFFFFF in label
            elif packed not in out.rows['partdrop']:
                assert label.get(key) == name or (name == 'ge_penzoil_gtr_99_b' and label.get(key) == special[name]), ('same number, another part', table, name, key)
    # stock parts, for the slots of the dropped ones: of the car the name holds; brake controller and ASM are in every car
    ours_cars = zt.names['GENERIC_CAR']
    want = collections.defaultdict(set)  # Spec II car label: table numbers
    for t, name in dropped:
        car = car_of(name, theirs_cars)
        if car:
            want[car].add(t)
        elif t in (NUMBER['BRAKECONTROLLER'], NUMBER['ASCC']):
            for c in theirs_cars:
                want[c].add(t)
    for car, tables in want.items():
        stock = zt.stock(retail, specii, car)
        for t in tables:
            if t not in stock:
                continue
            assert stock[t] in zt.ids(retail, TABLES[t]).values(), ('stock part without a row', car, TABLES[t])
            assert (t << 32 | stock[t]) not in out.rows['partdrop']
            # (a hidden car under both its keys: Spec II's and Z-tune's)
            for key in {theirs_cars[car], ours_cars[car]}:
                out.rows['stock'].setdefault(key, []).append(t << 32 | stock[t])


def image_parts(out, retail, specii, zt):
    """Spec II's turbo kit, AWD and supercharger rows for the disc's cars that Z-tune has only with the image (vspec.cpp
    SpecIIPartsMade; they are not in specii_cars.bin, and a fitted part with no row leaves func_004413C8 the last row read)"""
    bare = ZTune(retail, specii, zt.z, image=False)
    theirs = {t << 32 | v[0] & 0xFFFFFFFF for t, v in ((v[0] >> 32, v) for v in out.rows['part'].values())}
    for table in ('TURBINEKIT', 'DRIVETRAIN', 'SUPERCHARGER'):
        t, have = NUMBER[table], bare.ids(retail, table)
        for name, key in zt.ids(retail, table).items():
            if name in have:
                assert have[name] == key, ('another key without the image', name)
                continue
            if t << 32 | key not in theirs:
                continue
            # the highest stage of the same car below it that Z-tune has on its own, else the lowest above
            near = sorted(n for n in have if n[:-1] == name[:-1])
            assert near, ('no stand-in', name)
            to = ([n for n in near if n < name] or near[:1])[-1]
            out.add('partneed', t << 32 | key, t << 32 | have[to], name)
    assert len(out.rows['partneed']) == 4, out.rows['partneed']
    assert not set(out.rows['partneed']) & {v for values in out.rows['stock'].values() for v in values}


def rivals(out, retail, specii, zt):
    """the ENEMY_CARS rows of Spec II's alone that Z-tune copies from the image under the same keys (vspec.cpp
    SpecIIEventsMade: its copy() and enemy(), over the opponents of Spec II's events and of the disc's changed races)"""
    z = zt.z
    tables = {}

    def tab(t):  # (Spec II's {key: name}, its rows, the disc's {name: key})
        if t not in tables:
            tables[t] = ({k: n for n, k in specii.ids(t).items()}, specii.table(t).rows, retail.ids(t))
        return tables[t]

    def copy(t, key):
        label, rows, disc = tab(t)
        if key not in label or key not in rows:
            return False
        if label[key] in disc:
            return disc[label[key]] == key
        return key not in disc.values()

    u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
    cars = set(retail.ids('GENERIC_CAR').values()) | {specii.ids('GENERIC_CAR')[n] for n in z.imported}

    def enemy(key):
        label, rows, disc = tab('ENEMY_CARS')
        r = rows.get(key)
        if r is None or len(r) < 24 or key not in label:
            return False
        if label[key] in disc:
            return True
        car, parts_, param = u32(r, 0), u32(r, 8), u32(r, 16)
        ok = car in cars and key not in disc.values()
        if ok and parts_ != 0xFFFFFFFF:
            row = tab('DEFAULT_PARTS')[1].get(parts_)
            ok = row is not None
            for o in range(0, len(row) - 7 if row is not None else 0, 8):
                k, slot = u32(row, o), u32(row, o + 4)
                for number_, t in z.tune_slots:
                    if ok and k != 0xFFFFFFFF and slot == number_:
                        names_, _, on_disc = tab(t)
                        theirs_ = k in names_ and names_[k] not in on_disc
                        new_car = theirs_ and any(c in names_[k] for c in z.imported)
                        ok = not theirs_ or new_car or (t != 'ENGINE' and copy(t, k))
            ok = ok and copy('DEFAULT_PARTS', parts_)
        return ok and (param == 0xFFFFFFFF or copy('DEFAULT_PARAM', param)) and copy('ENEMY_CARS', key)

    seen = set()

    def pool(disc, key):
        path = disc.dir + 'RACES/00000023%08X' % key
        return disc.vol.read(path) if path in disc.vol.files else b''

    def take(f):
        for i in range(u32(f, 0) if len(f) >= 8 else 0):
            if 8 + 16 * i + 16 > len(f):
                break
            seen.add(u32(f, 8 + 16 * i))

    theirs, mine = specii.ids('RACE'), retail.ids('RACE')
    rows, was = specii.table('RACE').rows, retail.table('RACE').rows
    for series in z.series:  # Spec II's events
        for name, key in theirs.items():
            if re.fullmatch(re.escape(series) + r'_[0-9]{4}', name) and len(rows[key]) >= 0x14:
                take(pool(specii, key))
    for name, key in mine.items():  # the disc's races Spec II gave other opponents
        if (theirs.get(name) != key or len(name) < 6 or not re.fullmatch(r'.*_[0-9]{4}', name) or name.startswith('sp_')
                or 'unused' in name or 'eventgen' in name):
            continue
        if key not in was or key not in rows or len(was[key]) != len(rows[key]) or len(rows[key]) < 0x14:
            continue
        f = pool(specii, key)
        if len(f) >= 8 and f != pool(retail, key):
            take(f)
    label, _, disc = tab('ENEMY_CARS')
    for k in sorted(seen):
        if enemy(k) and label[k] not in disc:
            assert k in out.rows['enemy'], ('a rival with no plain car', label[k])
            out.add('rival', k, 0, label[k])


def paints(out, retail, specii, zt):
    z = zt.z
    theirs, disc = specii.ids('GENERIC_CAR'), retail.ids('GENERIC_CAR')
    variation = lambda d, car: struct.unpack_from('<I', d.table('CAR_VARIATION_american').rows[d.ids('GENERIC_CAR')[car]])[0]
    all_rows = {}
    for d in (retail, specii):
        rows = all_rows[d] = collections.defaultdict(dict)
        text = d.texts('american_StrDB.sdb')
        for key, row in d.list_rows('VARIATIONamerican'):
            model, num, _, name = struct.unpack_from('<4I', row)
            rows[key][num] = (text[name], struct.unpack_from('<I', row, 0x24)[0], text[model])
    more, extra = 0, 0
    for car in sorted(theirs):
        s = all_rows[specii][variation(specii, car)]
        if car in disc:
            assert variation(specii, car) == variation(retail, car)
            r = all_rows[retail][variation(retail, car)]
            assert set(r) <= set(s), car
            if set(s) - set(r):
                # (their numbers are 1 to the count, so a byte >= the count is one of Spec II's added paints)
                assert sorted(r) == list(range(1, len(r) + 1)) and min(set(s) - set(r)) > len(r), car
                out.add('paint', disc[car], len(r), car)
                more, extra = more + 1, extra + len(set(s) - set(r))
            continue
        if car in z.imported:
            continue
        # a hidden car: its paints in Z-tune are kHiddenCars', under the VARIATION key that is its new car key (vspec.cpp
        # gives CAR_VARIATION +0 that; Spec II's VARIATION key is another number, and may be a disc car's key)
        model, ours = z.hidden_paints[car]
        models = {m for _, _, m in s.values()}
        if models == {model}:
            assert set(s) <= set(ours), ('a paint Z-tune has not', car)
            continue
        assert car in ('altezza_rs200_98', 'altezza_as200_98'), ('another model', car, models, model)
        # each has the other's model: the same paint is the one of the same colour
        to = {}
        norm = lambda t: ' '.join(w for w in t.lower().split() if w not in ('pearl', 'mica', 'metallic'))
        for num, (name, colour, _) in s.items():
            match, = [n for n, (_, c) in ours.items() if c & 0xFFFFFF == colour & 0xFFFFFF]
            assert norm(ours[match][0]) == norm(name), (car, name, ours[match][0])
            to[num] = match
        assert sorted(to.values()) == sorted(ours), car
        for num, match in to.items():
            if num != match:
                out.add('colour', theirs[car] << 8 | (num - 1), match - 1, '%s %s' % (car, s[num][0]))
    assert (more, extra) == (13, 15), (more, extra)


def moved_races(retail, specii):
    """{a race's key in Spec II: the disc's key of that race} where Spec II dropped a race and put a later one of the event in
    its row, and the other way round: the Sunday Cup's third is the disc's fourth (vspec.cpp SpecIIEventsMade, movedFrom)"""
    theirs, disc = specii.ids('RACE'), retail.ids('RACE')
    course = lambda d, k: d.table('RACE').rows[k][:4]
    out = {}
    for n, key in disc.items():
        if theirs.get(n) != key or not re.fullmatch(r'.+_\d{4}', n) or re.search(r'^sp_|unused|eventgen', n):
            continue
        now = course(specii, key)
        if now == course(retail, key):
            continue
        for m in sorted(disc):
            if re.fullmatch(re.escape(n[:-2]) + r'\d\d', m) and m not in theirs and disc[m] not in out and course(retail, disc[m]) == now:
                out[key], out[disc[m]] = disc[m], key
                break
    return out


def races(out, retail, specii, zt):
    z = zt.z
    theirs, disc = specii.ids('RACE'), retail.ids('RACE')
    ordinal = {}
    for d in (specii, retail):
        t = d.table('RACE')
        assert t.order == sorted(set(t.order)) and set(t.order) == set(d.ids('RACE').values())
        ordinal[d] = {k: i for i, k in enumerate(t.order)}
        assert len(t.order) <= 768  # the result words, one a row by ordinal (func_00430E38)
    label = {k: n for n, k in disc.items()}
    moved = moved_races(retail, specii)
    assert len(moved) == 22, moved  # (the Sunday Cup, and ten hard rallies now run in reverse only)
    home = {}  # Spec II label: Z-tune label
    for name, key in theirs.items():
        series = name[:-5] if re.fullmatch(r'.+_\d{4}', name) else None
        if series in z.series:  # Z-tune's row of Spec II's event (SpecIIEventsMade); its result goes to modevents.ini
            code = name[:2] + '_zzs2' + name[3:-5] + 'x' + name[-5:]
            assert code not in disc and new_key(code) > max(disc.values())
            out.add('modrace', ordinal[specii][key], 0, code)
            out.add('racekey', key, new_key(code), name)
            home[name] = code
            continue
        if name == 'eventgen_2car_0000' or (name != 'am_ff_0003' and key not in label):
            out.add('racelost', ordinal[specii][key], 0, name)
            out.add('racekey', key, NO_RACE, name)
            continue
        # (that one's course and laps are retail's 0002)
        target = disc['am_ff_0002'] if name == 'am_ff_0003' else moved.get(key, key)
        home[name] = label[target]
        out.add('race', ordinal[specii][key], ordinal[retail][target], name)
        if target != key:
            out.add('racekey', key, target, name)
    for name, to in home.items():
        out.add('racename', name, to)
    out.unique('race')
    out.unique('racename')
    out.unique('racekey', (NO_RACE,))
    assert len(out.rows['modrace']) == 69 and len(out.rows['race']) + 69 + len(out.rows['racelost']) == len(theirs)
    assert len(out.rows['racelost']) == 17, sorted(v[1] for v in out.rows['racelost'].values())
    # a series row is <series>_RR00, RR its number of rounds (func_003EF0E8), rounds 01 to RR beside it
    series_row = re.compile(r'.+_(\d\d)00')
    for names in (theirs, disc):
        for name in names:
            m = series_row.fullmatch(name)
            if m and int(m[1]) and not name.startswith('unused_'):
                rounds = [n for n in names if re.fullmatch(re.escape(name[:-2]) + r'\d\d', n) and n != name]
                assert len(rounds) == int(m[1]), (name, rounds)
    for name, to in home.items():
        m, n = series_row.fullmatch(name), series_row.fullmatch(to)
        assert bool(m) == bool(n), ('a series row against a race', name, to)
        if m and int(n[1]) != int(m[1]):
            out.add('serieslen', name, int(n[1]) - int(m[1]), to)


def courses(out, retail, specii, zt):
    theirs, disc, ours = specii.ids('COURSE'), retail.ids('COURSE'), zt.names['COURSE']
    base = {'tt_infineon': 'infineon', 'tt_suzuka': 'suzuka', 'tt_tsukuba': 'tsukuba'}
    for name, key in theirs.items():
        if name in ours:
            assert ours[name] == key
        else:
            out.add('course', key, disc[base[name]], name)
    assert {k: v[0] for k, v in out.rows['course'].items()} == {178: 67, 179: 99, 180: 10}


def presents(out, retail, specii, zt):
    """bits of MPresent: the row's place in PresentData, 0x364 + the place in PresentTimeData (func_00439D98, 00439DE0)"""
    z = zt.z
    path = 'projects/gtmode/US_carlist.adc'
    kinds = ('condition', 'detail', 'type', 'content', 'content2')
    rows = lambda d, m: list(zip(*[d.lists(path, m)[k + '_carlist'] for k in kinds]))
    for d in (retail, specii):
        lists = d.lists(path, 'PresentData')
        assert len({len(lists[k + '_carlist']) for k in kinds}) == 1
    R, S = rows(retail, 'PresentData'), rows(specii, 'PresentData')
    assert (len(R), len(S)) == (172, 204), (len(R), len(S))
    where = {r[:3]: i for i, r in enumerate(R)}
    assert len(where) == len(R)
    # Z-tune's rows after the disc's (vspec_script.cpp AddedPrizes): one an added event that gives a car, by its code
    added = {}
    for cond, detail, kind, car, _ in S:
        series = detail[:-5]
        if cond == 'win' and kind == 'car' and series in z.series and detail[-5] == '_' and car in zt.names['GENERIC_CAR']:
            added[series[:2] + '_zzs2' + series[3:] + 'x' + detail[-5:]] = detail
    new_bit = {added[code]: len(R) + i for i, code in enumerate(sorted(added))}
    assert len(new_bit) == 21
    renumbered, moved = [], 0
    for j, (cond, detail, kind, _, _) in enumerate(S):
        if cond == 'mission_1st' and detail in ('1,5', '6,10'):
            continue  # retail's one present for missions 1 to 10 needs both bits: in the converters' code
        i = where.get((cond, detail, kind))
        name = '%s:%s' % (cond, detail)
        if cond == 'win' and detail in new_bit:
            i, moved = new_bit[detail], moved + 1
        elif i is None and j < len(R) and (R[j][0], R[j][2], R[j][1][:-5]) == (cond, kind, detail[:-5]):
            i = j  # the same series under another number of rounds: its results carry by row key
            renumbered.append(j)
        if i is not None:
            out.add('present', j, i, name)
    # the prizes whose car is another in the two games (retail's one for missions 1 to 10 against Spec II's two)
    for j, (cond, detail, kind, car, car2) in enumerate(S):
        i = 164 if j in (164, 165) else out.rows['present'].get(j, (None,))[0]
        if i is not None and i < len(R) and R[i][3:] != (car, car2):
            out.add('prizediff', j, 0, '%s:%s' % (cond, detail))
    assert renumbered == [18, 19, 21, 48, 61, 65, 85, 88, 89, 97, 98], renumbered
    assert moved == 21 and [out.rows['present'][j][0] for j in (34, 57)] == [180, 182]
    assert [j for j in range(len(S)) if j not in out.rows['present']] == [164, 165, 170, 179, 180, 181] + list(range(193, 201))
    assert [S[j][1] for j in (164, 165)] == ['1,5', '6,10'] and R[164][1] == '1,10'
    assert sorted(v[0] for v in out.rows['present'].values()) == [i for i in range(len(R) + 21) if i not in (34, 57, 164)]
    T, U = rows(retail, 'PresentTimeData'), rows(specii, 'PresentTimeData')
    assert T == U and len(T) == 25
    for i, t in enumerate(T):
        out.add('present', 0x364 + i, 0x364 + i, '%s:%s' % t[:2])
    out.unique('present')


def event_lists(d):
    """{name: (strings, lists named)} of the event lists of GT Mode's EventData: a hall's is its name and then a race code an
    EventInfo call; AllEvents names the lists the game's totals go over"""
    _, code, end = adc_dump.parse(d.vol.read('projects/gtmode/gtmode.adc'))
    out = {}
    for part in adc_dump.walk(code):
        here, inst = None, part.insts
        for i, (_, _, op, args, _) in enumerate(inst):
            if op == 'ModuleDefine':
                here = args[0]
            if op != 'StaticDefine' or here != ['EventData'] or not args[0].endswith('Events'):
                continue
            strings, names = [], []
            for (_, _, o, a, _) in inst[i + 2:]:
                if o == 'Assign':
                    break
                if o == 'StringConst':
                    strings.append(a[0])
                elif o in ('VariablePush', 'VariableLoad') and a[0][-1] != 'EventInfo':
                    names.append(a[0][-1])
            out[args[0]] = (strings, names)
    return out


def counted(out, retail, specii):
    """the result words each game's getRaceEventRecordStatistics adds up (A-spec points, wins): the sub-races of AllEvents'
    events (extractSubRaceCode; a championship's own row too), the missions from 1 while the table has one, and in retail
    the Family Cup"""
    for kind, d, missions in (('count2', specii, 40), ('countz', retail, 34)):
        ids, lists, order = d.ids('RACE'), event_lists(d), d.table('RACE').order
        codes = []
        for name in lists['AllEvents'][1]:
            for code in lists[name][0][1:]:  # (the first string is the hall's own name)
                subs = []
                for i in range(1, 99):
                    if '%s%02d' % (code[:-2], i) not in ids:
                        break
                    subs.append('%s%02d' % (code[:-2], i))
                if not subs and code in ids:
                    subs = [code]
                if code[-4:].isdigit() and int(code[-4:-2]) > 0 and code[-2:] == '00':
                    subs.append(code)
                codes += subs
        i = 1
        while 'usl0m%04d' % i in ids:
            codes.append('usl0m%04d' % i)
            i += 1
        assert i - 1 == missions, (kind, i - 1)
        if d is retail:
            codes.append('family')
        assert len(set(codes)) == len(codes) and len(codes) > 500, (kind, len(codes))
        for code in codes:
            if code in ids:
                out.add(kind, order.index(ids[code]), 0, code)


def arcade_courses(out, retail):
    """the courses the arcade has a course module for (CourseData.ArcadeCourse): a favourite course it has not is nil to
    get_crslist, and the game crashes"""
    _, code, end = adc_dump.parse(retail.vol.read('projects/arcade/arcade.adc'))
    ids = retail.ids('COURSE')
    for part in adc_dump.walk(code):
        inst = part.insts
        for i, (_, _, op, args, _) in enumerate(inst):
            if op != 'StaticDefine' or not any(x[2] in ('VariablePush', 'VariableLoad') and 'ArcadeCourse' in str(x[3])
                                               for x in inst[i + 1:i + 6]):
                continue
            label = next(x[3][0] for x in inst[i + 1:i + 8] if x[2] == 'StringConst')
            out.add('arcourse', ids[label], 0, label)
    assert len(out.rows['arcourse']) == 70, len(out.rows['arcourse'])


def spec_cars(out, specii):
    """every car of Spec II v1.10: a save with another car is not 1.10's"""
    for name, key in specii.ids('GENERIC_CAR').items():
        out.add('speciicar', key, 0, name)


def car_list(out, retail, specii):
    """the cars a new game may already use (InitData.car_carlist, set by the boot script): the disc's that Spec II's lacks"""
    path = 'projects/boot/US_carlist.adc'
    r, s = (set(d.lists(path, 'InitData')['car_carlist']) & set(d.ids('GENERIC_CAR')) for d in (retail, specii))
    for name in r - s:
        out.add('carlist', retail.ids('GENERIC_CAR')[name], retail.ids('GENERIC_CAR')[name], name)
    assert len(out.rows['carlist']) == 4, sorted(r - s)


def titles(out, retail, specii):
    """names of courses and events as the menus of Spec II show them"""
    menus = [specii.rtext('projects/%s/US/rtext.rt2' % p) for p in ('arcade', 'gtmode')]
    for name, key in specii.ids('COURSE').items():
        title = next((m['CourseName'][name] for m in menus if name in m.get('CourseName', {})), None)
        assert title, ('a course with no name', name)
        out.add('coursename', key, 0, '%s %s' % (name, one_line(title)))
    events = menus[1]['EventName']
    for name in specii.ids('RACE'):
        if re.match(r'jp_(mazda_testnew1|suzuki_escudo)_', name):   # (test rows, under a developer's text)
            continue
        mission = re.fullmatch(r'usl0m00(\d\d)', name)
        title = 'Mission %d' % int(mission[1]) if mission else events.get(re.sub(r'_\d{4}$', '', name))
        if title:
            out.add('racetitle', name, 0, one_line(title))


def ztune_only(out, retail, zt):
    """the part ids Z-tune has that GT4's disc has not: a car wearing one is Z-tune's alone"""
    for table in PART_TABLES:
        disc = set(retail.ids(table).values())
        for name, key in zt.ids(retail, table).items():
            if key not in disc and NUMBER[table] << 32 | key not in out.rows['zonly']:
                out.add('zonly', NUMBER[table] << 32 | key, 0, name)


def check(out, retail, zt):
    """every target is a row of Z-tune's tables as they are with the Spec II image"""
    keys = {NUMBER[t]: set(zt.ids(retail, t).values()) for t in TABLES if zt.ids(retail, t)}
    cars_, to = keys[NUMBER['GENERIC_CAR']], lambda kind: [v[0] for v in out.rows[kind].values()]
    for kind in ('car', 'carneed', 'enemy', 'carlist', 'diarycar'):
        assert set(to(kind)) <= cars_, kind
    assert set(out.rows['paint']) <= cars_
    for packed in to('part') + to('partneed') + [v for values in out.rows['stock'].values() for v in values]:
        assert packed & 0xFFFFFFFF in keys[packed >> 32], hex(packed)
    assert set(to('course')) <= keys[NUMBER['COURSE']]
    codes = {new_key(v[1]) for v in out.rows['modrace'].values()}
    assert set(to('racekey')) <= keys[NUMBER['RACE']] | codes | {NO_RACE}
    assert {v[1] for v in out.rows['modrace'].values()} <= set(to('racename'))
    assert all(0 <= n < 768 for kind in ('race', 'modrace', 'racelost') for n in out.rows[kind])
    assert all(0 <= n < 768 for n in to('race'))


HEADER = """\
# What the ids of a Spec II v1.10 save are in Z-tune. Made by tools/specii_save_map.py from both discs: do not edit.
# kind <tab> from <tab> to <tab> name. Numbers are decimal or 0x hex. Where a kind has no row for an id, it is the same.
# car      Spec II car key -> Z-tune key (the hidden cars)
# carneed  car key, the same: a car that needs Spec II's disc or specii_cars.bin; label and name
# enemy    Spec II ENEMY_CARS key the disc has not -> Z-tune car key
# part     table<<32|key -> table<<32|key
# partdrop table<<32|key -> 0: no such part in Z-tune; the car's `stock` row of that table, else none
# stock    car key (Spec II's or Z-tune's) -> table<<32|key, its stock part where a partdrop part may have been fitted
# partneed Z-tune table<<32|key (after `part`) -> the part to fit instead: one Z-tune has only with Spec II's disc
# wheelonly wheel key -> 0: a wheel only Spec II has: Z-tune adds its row from Spec II's disc or specii_cars.bin
# wheelnone wheel key -> 0: a wheel with no model on either disc: taken off
# carname  Spec II car key (and a hidden car's Z-tune key) -> 0; name: the label, and the name a player sees
# coursename Spec II course key -> 0; name: the label and the title
# racetitle Spec II race label -> 0; name: the title of its event, or "Mission N"
# diarycar Spec II ENEMY_CARS key of a row the disc has too -> Z-tune car key (diary entries of getting or selling a car)
# zonly    table<<32|key -> 0: a part Z-tune has and GT4's disc has not
# rival    Spec II ENEMY_CARS key -> 0: an opponent's row Z-tune copies from Spec II's disc under the same key
# race     Spec II result-word ordinal -> retail ordinal (every race that has a place in the save)
# racekey  Spec II RACE key -> Z-tune key, where they differ (0xFFFFFFF0: no such race)
# racename Spec II race label -> Z-tune label (every race that has one)
# serieslen Spec II series row label -> Z-tune's rounds less Spec II's (only where not 0); name: Z-tune's label
# modrace  Spec II ordinal -> 0; name: the code its word is kept under in modevents.ini
# racelost Spec II ordinal -> 0: a race Z-tune has not
# course   Spec II course key -> Z-tune key
# colour   Spec II car key<<8|paint byte -> paint byte
# A packed car's VARIATION id (+0x10) is NOT a car key: copy it, except for a car in `car`, where it is 0x2A<<32|the car's
# new key (Spec II's VARIATION keys are other numbers, and some equal other cars' keys).
# paint    car key -> the paints it has without Spec II's disc (the cars Spec II gives more)
# present  Spec II prize bit -> Z-tune bit. 164 and 165 (missions 1-5 and 6-10) have no row: retail's bit 164
# prizediff Spec II prize bit -> 0: its car is another than the one GT4 gives there
#          (missions 1-10) is set only when both are, by the converter
# carlist  car key, the same: available in a new game of Z-tune's, not in Spec II's
# count2   Spec II ordinal -> 0: a word Spec II adds up in its GT Mode totals (A-spec points, wins)
# countz   retail ordinal -> 0: a word Z-tune adds up in its own
# arcourse course key -> 0: a course retail's arcade knows: the only ones a favourite course may be
# speciicar car key -> 0: a car of Spec II v1.10
"""
KINDS = ('car carneed carname enemy diarycar rival part partdrop partneed stock wheelonly wheelnone zonly race racekey racename '
         'serieslen racetitle modrace racelost course coursename colour paint present prizediff carlist count2 countz arcourse speciicar').split()


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    retail, specii = Disc(sys.argv[1], RETAIL_DIR), Disc(sys.argv[2], SPECII_DIR)
    zt = ZTune(retail, specii, read_ztune_lists())
    out = Out()
    cars(out, retail, specii, zt)
    parts(out, retail, specii, zt)
    image_parts(out, retail, specii, zt)
    rivals(out, retail, specii, zt)
    paints(out, retail, specii, zt)
    races(out, retail, specii, zt)
    courses(out, retail, specii, zt)
    presents(out, retail, specii, zt)
    car_list(out, retail, specii)
    counted(out, retail, specii)
    arcade_courses(out, retail)
    spec_cars(out, specii)
    titles(out, retail, specii)
    ztune_only(out, retail, zt)
    check(out, retail, zt)
    assert set(out.rows) == set(KINDS), set(KINDS) ^ set(out.rows)
    lines = []
    for kind in KINDS:
        for frm in sorted(out.rows[kind]):
            if kind == 'stock':  # several rows a car, one a table
                lines += ['stock\t%s\t%s\t-' % (number(frm), number(v)) for v in sorted(out.rows[kind][frm])]
            else:
                to, name = out.rows[kind][frm]
                lines.append('%s\t%s\t%s\t%s' % (kind, number(frm), number(to), name))
    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[3])), exist_ok=True)
    with open(sys.argv[3], 'w', encoding='utf-8', newline='\n') as f:
        f.write(HEADER + '\n'.join(lines) + '\n')
    print(', '.join('%s %d' % (k, sum(len(v) for v in out.rows[k].values()) if k == 'stock' else len(out.rows[k])) for k in KINDS))
    print('%d rows, %d bytes' % (len(lines), os.path.getsize(sys.argv[3])))


if __name__ == '__main__':
    main()
