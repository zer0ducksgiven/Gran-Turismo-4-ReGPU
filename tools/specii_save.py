"""A Spec II v1.10 save as a Z-tune (retail GT4) save.

  py -3 -I tools/specii_save.py convert SPECII_SAVE_DIR OUT_CARD_DIR
  py -3 -I tools/specii_save.py dump SAVE_DIR [--names]          every field of either game's save, as JSON
  py -3 -I tools/specii_save.py compare SPECII_SAVE_DIR ZTUNE_SAVE_DIR
  py -3 -I tools/specii_save.py selftest

A save folder holds the data file (BASCUS-97436GAMEDATA, or BASCUS-97328GAMEDATA), `garage`, icon.sys and icon0.ico; a card
folder that has that folder inside it will do too. The ids that differ between the games come from
launcher/GT4Launcher/Data/specii_save_map.tsv (tools/specii_save_map.py). Spec II's program is the GT4 Online beta's, so
its save has the beta's layout. "Offset" here is in the decrypted data file, after its 8 bytes of cipher words.
"""
import argparse, io, json, math, os, random, re, struct, sys, tempfile, zlib

MAP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'launcher', 'GT4Launcher', 'Data', 'specii_save_map.tsv')
M = 0xFFFFFFFF
NONE = 0xFFFFFFFFFFFFFFFF   # no id
NO_TIME = 359999999         # 0x157529FF: an empty time
NO_RESULT = 0x0000FFF0      # a race without a result
FIRST_DAY = 2453462         # 2005-04-02, a new game's date (func_0042EF90)
# tables of a 64-bit id, table << 32 | row key (names at retail 0x6234B0, the same list in the beta)
TABLES = ('GENERIC_CAR BRAKE BRAKECONTROLLER SUSPENSION ASCC TCSC CHASSIS RACINGMODIFY LIGHTWEIGHT STEER DRIVETRAIN GEAR '
          'ENGINE NATUNE TURBINEKIT PORTPOLISH ENGINEBALANCE DISPLACEMENT COMPUTER INTERCOOLER MUFFLER CLUTCH FLYWHEEL '
          'PROPELLERSHAFT LSD FRONTTIRE REARTIRE NOS SUPERCHARGER WHEEL WING TIRESIZE TIRECOMPOUND TIREFORCEVOL COURSE '
          'RACE DEFAULT_PARTS DEFAULT_PARAM ENEMY_CARS CAR_NAME_ COURSE_NAME_ CAR_VARIATION_ VARIATION').split()
T_CAR, T_WHEEL, T_COURSE, T_RACE, T_ENEMY, T_VARIATION = 0, 29, 34, 35, 38, 42
VALENCIA = 177   # Spec II's time trial course that Z-tune has, with the disc
# the slots a part id's table names, for the report
SLOT_NAMES = ('car', 'brakes', 'brake controller', 'suspension', 'stability control', 'traction control', 'body reinforcement',
              'racing modification', 'weight reduction', 'steering', 'drivetrain', 'gearbox', 'engine', 'engine tune', 'turbo kit',
              'port polishing', 'engine balancing', 'displacement increase', 'computer chip', 'intercooler', 'exhaust', 'clutch',
              'flywheel', 'propeller shaft', 'limited slip differential', 'front tires', 'rear tires', 'nitrous', 'supercharger',
              'wheels', 'wing', 'tire size', 'tire compound', 'tire grip')


class SaveError(Exception):
    """a save that cannot be read or converted; the text is for the player"""


# ================================================================ the ciphers (func_001D4D10, 001CB900, 001CEAA8)

def mt_bytes(seed, words):
    """`words` outputs of the game's Mersenne Twister (init_genrand(seed)), little-endian"""
    s = [seed & M]
    for i in range(1, 624):
        s.append((1812433253 * (s[-1] ^ (s[-1] >> 30)) + i) & M)
    r = random.Random()
    r.setstate((3, tuple(s) + (624,), None))
    return r.getrandbits(32 * words).to_bytes(4 * words, 'little') if words else b''


def words_of(b):
    return struct.unpack('<%dI' % (len(b) // 4), b)


def pack_words(w):
    return struct.pack('<%dI' % len(w), *w)


# the beta's table for its generator's bytes (0x731C98)
SBOX = bytes.fromhex(
    '008040c020a060e0109050d030b070f0088848c828a868e8189858d838b878f8048444c424a464e4149454d434b474f40c8c4ccc2cac6cec'
    '1c9c5cdc3cbc7cfc028242c222a262e2129252d232b272f20a8a4aca2aaa6aea1a9a5ada3aba7afa068646c626a666e6169656d636b676f6'
    '0e8e4ece2eae6eee1e9e5ede3ebe7efe018141c121a161e1119151d131b171f1098949c929a969e9199959d939b979f9058545c525a565e5'
    '159555d535b575f50d8d4dcd2dad6ded1d9d5ddd3dbd7dfd038343c323a363e3139353d333b373f30b8b4bcb2bab6beb1b9b5bdb3bbb7bfb'
    '078747c727a767e7179757d737b777f70f8f4fcf2faf6fef1f9f5fdf3fbf7fff')


def lcg(seed, n, beta):
    """`n` words of the game's linear generator (func_005D2680's); the beta passes each through SBOX (beta 0x52E318)"""
    v, raw = seed & M, []
    for _ in range(n):
        v = (v * 17 + 17) & M
        raw.append(v)
    if not beta:
        return [x ^ (((x << 16) | (x >> 16)) & M) for x in raw]
    out = []
    for y in words_of(pack_words(raw).translate(SBOX)):
        x = (y * 257 + 257) & M
        out.append(y ^ (((x << 16) | (x >> 16)) & M))
    return out


def mix(d, at, span, f):
    """swap the four bytes at `at` with those a fraction f of the span further on (the game's float is single)"""
    o = at + int(struct.unpack('<f', struct.pack('<f', f))[0] * (span - 4))
    d[at:at + 4], d[o:o + 4] = d[o:o + 4], d[at:at + 4]


MIX_A, MIX_B = float.fromhex('0x1.161910p-3'), float.fromhex('0x1.4f49cep-1')


def dec_main(raw, beta):
    """the data file -> (payload, its first word k0)"""
    d, n = bytearray(raw), len(raw)
    mix(d, 0, n, MIX_B)
    mix(d, 4, n - 4, MIX_A)
    k0, k4 = struct.unpack_from('<II', d)
    w = (n - 8) // 4
    p = pack_words([((a + b) & M) ^ c for a, b, c in
                    zip(words_of(bytes(d[8:])), lcg(k4 ^ k0, w, beta), words_of(mt_bytes(k4 + k0, w)))])
    if zlib.crc32(p) != k4:
        raise SaveError('The save data file is damaged (its checksum does not match).')
    return p, k0


def enc_main(p, k0, beta):
    k4, w, n = zlib.crc32(p), len(p) // 4, len(p) + 8
    q = [((a ^ c) - b) & M for a, b, c in zip(words_of(p), lcg(k4 ^ k0, w, beta), words_of(mt_bytes(k4 + k0, w)))]
    d = bytearray(struct.pack('<II', k0, k4) + pack_words(q))
    mix(d, 4, n - 4, MIX_A)
    mix(d, 0, n, MIX_B)
    return bytes(d)


# The shuffles' draws: j = (u32 as float / 2^32) * (k + 1), cut to an integer. The float is the draw rounded as the game's
# build does it (func_00579548) and the product is the EE's (func_005D2818, 005D2900): (nearest, the EE's multiply).
ZTUNE_DRAW = (True, True)    # Z-tune: the conversion to float is native (round to nearest), the multiply EE-exact
PS2_DRAW = (False, True)     # a PS2, or an EE-exact build: cut to 24 bits, the EE's multiply
PCSX2_DRAW = (False, False)  # PCSX2: cut to 24 bits, the exact product
DRAWS = (ZTUNE_DRAW, PS2_DRAW, PCSX2_DRAW)   # what a shuffled block written here must read the same under
TRIES = 4096                                  # of a stamp or a seed that does


def booth_short(a, b):
    """the EE multiplier's error on two 24-bit mantissas: whether its partial Booth tree takes 2^15 off the product
    (game_native.c ee_mul_mant)"""
    A = (0, a, a, a + a, ~(a + a) & M, ~a & M, ~a & M, 0)
    neg = (0, 0, 0, 0, 1, 1, 1, 0)
    T = lambda k: b >> (2 * k - 1) & 7
    D = lambda k: A[T(k)] << (2 * k) & M
    lo = lambda x, y, z: x ^ y ^ z
    hi = lambda x, y, z: (((x ^ y) & z) | (x & y)) << 1 & M
    d0, d1, d2, d3, d4, d5, d6 = A[b << 1 & 7], D(1), D(2), D(3), D(4) & ~0x7FF, D(5), D(6)
    d7 = D(7) | ((d5 & 0x400) + (neg[T(5)] << 10))
    l0, h0 = lo(d1, d2, d3), hi(d1, d2, d3)
    l1, h1 = lo(d4, d5 & ~0xFFF, d6), hi(d4, d5 & ~0xFFF, d6) | neg[T(6)] << 12 | (d5 & 0x800)
    l2, h2 = lo(d0, l0, h0), hi(d0, l0, h0)
    l3, h3 = lo(d7, l1, h1), hi(d7, l1, h1)
    l4, h4 = lo(h2, l3, h3), hi(h2, l3, h3)
    l5, h5 = lo(l2, l4, h4), hi(l2, l4, h4) + (neg[T(7)] << 14)
    return (l5 ^ h5 ^ (a * b & M)) & 0x8000 != 0


def draw(y, n, rule):
    """the integer below n that the word y gives"""
    nearest, ee = rule
    d = y.bit_length() - 24
    if d > 0:
        y = (y + (1 << d - 1) - 1 + (y >> d & 1) if nearest else y) >> d << d
    p = y * n
    j = p >> 32
    if ee and p & M < 0x40000 and y:   # (only a product this close above an integer can be taken below it)
        e, ln = y.bit_length() - 1, n.bit_length() - 1
        a, b = y >> e - 23 if e >= 23 else y << 23 - e, n << 23 - ln
        j = (a * b - (0x8000 if booth_short(a, b) else 0)) >> 78 - e - ln
    return min(j, n)


def swap_targets(seed, n, rules):
    """for each rule, the swaps (k, j) of the game's shuffle of n things keyed by MT(seed), in the order it makes them"""
    words = words_of(mt_bytes(seed, n - 1))
    out = []
    for rule in rules:
        # (j = n comes of a word that rounds to 2^32, one in 2^25: the game swaps with what lies past the block)
        out.append([(k, min(draw(y, k + 1, rule), n - 1)) for k, y in zip(range(n - 1, 0, -1), words)])
    return out


def swap_bits(b, swaps):
    n = len(b) * 8
    bits = list(format(int.from_bytes(b, 'little'), '0%db' % n)[::-1])
    for i, j in swaps:
        bits[i], bits[j] = bits[j], bits[i]
    return int(''.join(bits[::-1]), 2).to_bytes(len(b), 'little')


def shuffle(b, seed, undo=False, rule=ZTUNE_DRAW):
    """the game's bit shuffle of a block, keyed by MT(seed)"""
    swaps = swap_targets(seed, len(b) * 8, (rule,))[0]
    return swap_bits(b, reversed(swaps) if undo else swaps)


def shuffle_for_all(seed, n_bytes):
    """(Z-tune's swaps, the bit pairs that must be equal for every rule in DRAWS to give the same block)"""
    every = swap_targets(seed, n_bytes * 8, DRAWS)
    places = []
    for swaps in every:
        at = list(range(n_bytes * 8))   # at[i]: where the bit now at i came from
        for i, j in swaps:
            at[i], at[j] = at[j], at[i]
        places.append(at)
    return every[0], {(a, b) for other in places[1:] for a, b in zip(places[0], other) if a != b}


def agree(block, pairs):
    return all(block[a >> 3] >> (a & 7) & 1 == block[b >> 3] >> (b & 7) & 1 for a, b in pairs)


def index_xor(d, seed):
    stream = words_of(mt_bytes(seed, 0x3C))
    d[:0x3C] = bytes(a ^ (w & 0xFF) for a, w in zip(d[:0x3C], stream))


def dec_index(block, key, beta):
    """the garage file's first 0x40 bytes (func_001CB9B8): whichever build wrote them, the key inside says it was right"""
    r = lcg(key, 2, beta)
    first = None
    for rule in (PS2_DRAW, PCSX2_DRAW, ZTUNE_DRAW) if beta else DRAWS:
        d = bytearray(shuffle(block, r[1], True, rule))
        stamp = struct.unpack_from('<I', d, 0x3C)[0] ^ r[0]
        struct.pack_into('<I', d, 0x3C, stamp)
        index_xor(d, key + stamp)
        if struct.unpack_from('<I', d, 0x38)[0] == key:
            return bytes(d)
        first = first or bytes(d)
    return first


def index_body(plain, key, stamp, r0):
    d = bytearray(plain)
    index_xor(d, key + stamp)
    struct.pack_into('<I', d, 0x3C, stamp ^ r0)
    return bytes(d)


def enc_index(plain, key, beta, rule=None):
    r = lcg(key, 2, beta)
    body = index_body(plain, key, struct.unpack_from('<I', plain, 0x3C)[0], r[0])
    return shuffle(body, r[1], False, rule or (PS2_DRAW if beta else ZTUNE_DRAW))


def enc_index_for_all(plain, key):
    """Z-tune's index block that every build reads: the stamp counts up from the save's until it does. Where none does
    (for some keys the bits that must agree cannot), the save's stamp, and Z-tune's reading alone."""
    r = lcg(key, 2, False)
    swaps, pairs = shuffle_for_all(r[1], 0x40)
    first = struct.unpack_from('<I', plain, 0x3C)[0] or 1
    for i in range(TRIES):
        stamp = (first + i) & M
        body = index_body(plain, key, stamp, r[0])
        if stamp and agree(body, pairs):
            return swap_bits(body, swaps)
    return swap_bits(index_body(plain, key, first, r[0]), swaps)


def dec_slot(slot, key, i, beta):
    """a garage slot (func_001CEEC0) -> (plain, its seed, its crc word)"""
    first = None
    for rule in (PS2_DRAW, PCSX2_DRAW, ZTUNE_DRAW) if beta else DRAWS:
        d = shuffle(slot, key + i, True, rule)
        seed, crc = struct.unpack_from('<II', d)
        w = (len(slot) - 8) // 4
        p = pack_words([((a + b) & M) ^ c for a, b, c in zip(words_of(d[8:]), lcg(crc, w, beta), words_of(mt_bytes(key ^ seed, w)))])
        if zlib.crc32(p[:0x500 if beta else 0x4C0]) == crc:
            return p, seed, crc
        first = first or (p, seed, crc)
    return first


def slot_body(plain, key, seed, crc, stream):
    w = len(plain) // 4
    q = [((a ^ c) - b) & M for a, b, c in zip(words_of(plain), stream, words_of(mt_bytes(key ^ seed, w)))]
    return struct.pack('<II', seed, crc) + pack_words(q)


def enc_slot(plain, key, i, seed, car_size, beta, rule=None):
    """(func_001CEAA8); the crc covers the car's own size only"""
    crc = zlib.crc32(plain[:car_size])
    body = slot_body(plain, key, seed, crc, lcg(crc, len(plain) // 4, beta))
    return shuffle(body, key + i, False, rule or (PS2_DRAW if beta else ZTUNE_DRAW))


def enc_slot_for_all(plain, key, i, seed, car_size):
    """Z-tune's slot that every build reads: the seed counts up from the one given until it does. Where none does, the
    seed given, and Z-tune's reading alone."""
    crc = zlib.crc32(plain[:car_size])
    stream = lcg(crc, len(plain) // 4, False)
    swaps, pairs = shuffle_for_all(key + i, len(plain) + 8)
    for n in range(TRIES):
        body = slot_body(plain, key, (seed + n) & M, crc, stream)
        if agree(body, pairs):
            return swap_bits(body, swaps)
    return swap_bits(slot_body(plain, key, seed, crc, stream), swaps)


def xor(a, b):
    return (int.from_bytes(a, 'little') ^ int.from_bytes(b, 'little')).to_bytes(len(a), 'little')


def filler(key, n, beta):
    """what a new garage file holds past its index (func_001CE630): a byte of MT(key) XOR LCG(key) each"""
    # (over a million of them: the generator's low bytes LANES at a time, in the 64-bit places of one big number)
    lanes_n, first, v, a, c = 2048, [], key & M, 1, 0
    for _ in range(lanes_n):
        v = (v * 17 + 17) & M
        first.append(v)
        a, c = a * 17 & M, (c * 17 + 17) & M          # v after lanes_n more steps is a * v + c
    ones = int.from_bytes(b'\x01\0\0\0\0\0\0\0' * lanes_n, 'little')
    lanes, mask, out = int.from_bytes(struct.pack('<%dQ' % lanes_n, *first), 'little'), ones * M, bytearray()
    while len(out) < n:
        raw = lanes.to_bytes(8 * lanes_n, 'little')
        if beta:     # y: the value through SBOX; then y ^ rotl16(y * 257 + 257)
            y = int.from_bytes(raw.translate(SBOX), 'little') & mask
            out += xor(y.to_bytes(8 * lanes_n, 'little')[0::8], (y * 257 + 257 * ones).to_bytes(8 * lanes_n, 'little')[2::8])
        else:        # v ^ rotl16(v)
            out += xor(raw[0::8], raw[2::8])
        lanes = lanes * a + c * ones & mask
    return xor(out[:n], mt_bytes(key, n)[0::4])


# ================================================================ the two layouts

class Layout:
    def __init__(s, **k): s.__dict__.update(k)


SPECII = Layout(beta=True, name='BASCUS-97436GAMEDATA', payload=0x3A178, game=0x3A170, slot=0x540, car=0x500, sheet=0x190,
                diary=0x270, records=0xB920, tail=0x13620, current=0x1363C, race=0x13B40, courses=0x14740, machine=0x26340,
                licences=0x26C20, available=0x36240, fav_cars=0x38650, fav_courses=0x38760, presents=0x38870, series=0x388F0,
                used=0x38980, options=0x389B0, menu=0x3A020)
ZTUNE = Layout(beta=False, name='BASCUS-97328GAMEDATA', payload=0x3A0B8, game=0x3A080, slot=0x500, car=0x4C0, sheet=0x178,
               diary=0x230, records=0xB8E0, tail=0x135E0, current=0x135FC, race=0x13AC0, courses=0x146C0, machine=0x262C0,
               licences=0x26BA0, available=0x361C0, fav_cars=0x385D0, fav_courses=0x386E0, presents=0x387F0, series=0x38870,
               used=0x38900, options=0x38930, menu=0x39F30)
SLOTS = 1000


def garage_size(L):
    return 0x40 + SLOTS * L.slot


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def s32(b, o): return struct.unpack_from('<i', b, o)[0]
def u64(b, o): return struct.unpack_from('<Q', b, o)[0]
def put32(b, o, v): struct.pack_into('<I', b, o, v & M)
def put64(b, o, v): struct.pack_into('<Q', b, o, v)


def read_file(path, what, size=None):
    try:
        with open(path, 'rb') as f:
            data = f.read((size or 0x100000) + 1)
    except OSError:
        raise SaveError('The save has no %s, or it cannot be read.' % what)
    if size is not None and len(data) != size:
        raise SaveError('The %s has the wrong size (it should be %d bytes).' % (what, size))
    return data


def save_folder(folder, L):
    """the folder that holds the data file: the one given, or the save folder inside a card folder"""
    if os.path.isdir(os.path.join(folder, L.name)):
        return os.path.join(folder, L.name)
    return folder


def load_save(folder, L):
    """read and check a save; nothing is written to it"""
    d = save_folder(folder, L)
    raw = read_file(os.path.join(d, L.name), 'data file ' + L.name, L.payload + 8)
    payload, k0 = dec_main(raw, L.beta)
    if (u32(payload, 0) != 0xFF60BAD3 or s32(payload, 4) != -(L.game - 0x10)
            or zlib.crc32(payload[0x10:L.game]) != u32(payload, 8)):   # (func_0043AA68)
        raise SaveError('The save data file is not a %s save.' % ('Spec II' if L.beta else 'GT4'))
    garage = read_file(os.path.join(d, 'garage'), 'garage file', garage_size(L))
    extra = {}
    for name in ('icon.sys', 'icon0.ico'):
        path = os.path.join(d, name)
        extra[name] = read_file(path, name) if os.path.isfile(path) and os.path.getsize(path) <= 1 << 20 else None
    return Layout(folder=d, card=folder if d != folder else None, payload=payload, k0=k0, garage=garage, icon_sys=extra['icon.sys'],
                  icon=extra['icon0.ico'])


# ================================================================ the id map

class IdMap:
    """specii_save_map.tsv: only the ids that are not the same number in both games (race, racename, present: all)"""

    def __init__(s, path=MAP):
        kinds = ('car carneed carname enemy diarycar rival part partdrop partneed stock wheelonly wheelnone zonly race racekey '
                 'racename serieslen racetitle modrace racelost course coursename colour paint present prizediff carlist count2 countz '
                 'arcourse speciicar').split()
        rows = {k: {} for k in kinds}
        try:
            with open(path, encoding='utf-8') as f:     # (universal newlines: LF or CR LF)
                lines = f.read().split('\n')
        except OSError:
            raise SaveError('The id map (specii_save_map.tsv) is missing.')
        for line in lines:
            if not line or line.startswith('#'):
                continue
            kind, frm, to, name = line.split('\t')
            if kind not in rows:
                raise SaveError('The id map has a kind of row this converter does not know: ' + kind)
            if kind not in ('racename', 'serieslen', 'racetitle'):
                frm = int(frm, 0)
            if kind != 'racename':
                to = int(to, 0)
            if kind == 'stock':
                rows[kind].setdefault(frm, []).append(to)
            else:
                rows[kind][frm] = (to, name)
        shown = lambda kind: {k: v[1].partition(' ')[2] for k, v in rows[kind].items()}   # "label Name"
        s.car_names, s.course_names = shown('carname'), shown('coursename')
        s.titles = {k: v[1] for k, v in rows['racetitle'].items()}
        s.racekey_label = {k: v[1] for k, v in rows['racekey'].items()}
        s.labels = {}   # car keys' labels, for dump --names
        for kind in ('carname', 'car'):
            for frm, (to, name) in rows[kind].items():
                s.labels[frm] = name.split(' ')[0]
                if kind == 'car':
                    s.labels[to] = name.split(' ')[0]
        s.carneed = set(rows['carneed'])
        s.stock = rows['stock']
        s.partdrop = {k: v[1] for k, v in rows['partdrop'].items()}
        s.wheelonly = set(rows['wheelonly'])
        s.wheelnone = {k: v[1] for k, v in rows['wheelnone'].items()}
        s.zonly = set(rows['zonly'])          # parts GT4's disc has not
        s.rival = set(rows['rival'])
        s.partneed = {k: v[0] for k, v in rows['partneed'].items()}   # Z-tune id: the id to fit without the disc
        s.modrace = {k: v[1] for k, v in rows['modrace'].items()}
        s.racelost = {k: v[1] for k, v in rows['racelost'].items()}
        for kind in ('car', 'enemy', 'diarycar', 'part', 'race', 'racekey', 'racename', 'serieslen', 'course', 'colour', 'paint',
                     'present'):
            setattr(s, kind, {k: v[0] for k, v in rows[kind].items()})
        s.carlist = sorted(rows['carlist'])
        s.count2, s.countz = sorted(rows['count2']), sorted(rows['countz'])
        s.prizediff = set(rows['prizediff'])
        s.arcourse, s.speciicar = set(rows['arcourse']), set(rows['speciicar'])

    def named(s, key):
        """the car's name, '' where the map has none"""
        return s.car_names.get(key, '') if key is not None else ''

    def ztune_car(s, key):
        """a car Z-tune has and GT4's disc has not"""
        return key in s.car or key in s.carneed


# ================================================================ Spec II -> Z-tune

# Every line there can be, in the order shown: what the player can do, what is lost, what is kept another way. The third:
# whether its count is of something they know. A code ending -needs-disc has nothing to say once the disc is set up.
LINES = (
    ('driving-needs-disc', 'do', False, "The car you're driving needs your Spec II disc: set it up in Z-tune before you play."),
    ('championship-needs-disc', 'do', False, 'Set up your Spec II disc in Z-tune before you play, or your championship in progress is cancelled.'),
    ('car-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to use these cars.'),
    ('part-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to keep these parts: without it, each car gets the nearest stage Z-tune has.'),
    ('paint-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to see these cars in their Spec II paint.'),
    ('wheel-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to see these cars on their Spec II wheels.'),
    ('events-needs-disc', 'do', True, "Set up your Spec II disc in Z-tune to see your results in Spec II's own events."),
    ('course-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to see your Valencia lap times.'),
    ('rivals-needs-disc', 'do', False, 'Set up your Spec II disc in Z-tune to race the same rivals in your championship.'),
    ('film-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune before you develop the films of these cars.'),
    ('film-paint-needs-disc', 'do', True, 'Set up your Spec II disc in Z-tune to see the Spec II paint in your films.'),
    ('unknown-car', 'do', True, "Some of your cars aren't Spec II v1.10's, and only v1.10 saves are known to convert whole."),
    ('licence-cheat', 'do', True, 'Turn the licence cheat on in Z-tune too, or the tests it passed for you will show as not passed.'),
    ('championship-laps', 'do', False, "Before you carry on your championship, set Z-tune's lap multiplier to match Spec II's."),
    ('lap-multiplier', 'do', False, "If you want Spec II's lap multiplier, set it again in Z-tune's launcher."),
    ('card-not-read', 'do', False, "To bring your photos and films too, choose the memory card's folder."),

    ('championship-cleared', 'lost', False, 'Your championship in progress has to be started again.'),
    ('car-restocked', 'lost', True, "These cars' parts couldn't be read, so they're back to the way you bought them."),
    ('part-removed', 'lost', True, "Z-tune doesn't have these parts, so they were taken off."),
    ('race-numbers', 'lost', True, 'GT4 has no race numbers, so these cars lose theirs.'),
    ('setting-dropped', 'lost', True, "These cars used suspension or weight settings of Spec II's that GT4 doesn't have."),
    ('events-lost', 'lost', True, "Z-tune can't show your results for these races and missions."),
    ('lap-record-dropped', 'lost', True, 'A course keeps only its ten best times, so some slower ones were left out.'),
    ('course-dropped', 'lost', True, "Z-tune's course list doesn't have Spec II's time trial courses."),
    ('favourite-course-dropped', 'lost', True, "Z-tune's Arcade doesn't have these courses, so they're no longer favourites."),
    ('list-full', 'lost', True, 'The save had more cars or courses than GT4 can hold, so some were left off.'),
    ('options-dropped', 'lost', False, "GT4 doesn't have these Spec II options."),
    ('spec2-settings', 'lost', False, "A GT4 save doesn't hold Spec II's own settings, so set them again in Z-tune's launcher where it has them."),
    ('deleted-car-stock', 'lost', True, 'Some cars you no longer have lost their old parts.'),
    ('stays-behind', 'lost', True, "Z-tune can't load Spec II's replays or ghosts, so they stay on the Spec II card."),
    ('online', 'lost', False, 'Your online account and online settings stay on the Spec II card.'),
    ('film-course', 'lost', True, "Films taken on Spec II's time trial courses stay on the Spec II card."),
    ('photo-damaged', 'lost', True, 'Some photos, films or slide shows are damaged and were left on the Spec II card.'),
    ('other-saves', 'lost', True, 'Other Spec II saves stay on the card.'),
    ('bad-id', 'lost', False, 'Some damaged entries in the save were cleared.'),

    ('aspec', 'changed', False, 'Your A-spec points will show differently: Z-tune counts some different races.'),
    ('completion', 'changed', False, 'Your game completion will show a different percentage: Z-tune counts some different races.'),
    ('part-replaced', 'changed', True, "Z-tune doesn't have these parts, so each car got its stock one instead."),
    ('wheel-removed', 'changed', True, "Neither disc has a model of these cars' wheels, so they're on their stock ones."),
    ('lap-record-moved', 'changed', True, "Your times on Spec II's time trial courses are now on the normal course."),
    ('favourite-course', 'changed', True, 'Favourite time trial courses are now the normal course.'),
    ('diary', 'changed', True, 'Some days in your diary are shown a little differently from Spec II.'),
    ('prizes', 'changed', True, "For some of what you've won, GT4 gives a different prize car. You keep Spec II's, and GT4's isn't added."),
    ('used-cars', 'changed', False, 'Used cars you bought this week may be for sale again.'),
    ('arcade-tuner', 'changed', False, 'The arcade tuner was switched off, because GT4 hides Gran Turismo Mode while one is on.'),
    ('game-zone', 'changed', False, 'The game zone setting was put back to the US one.'),
    ('language', 'changed', False, 'The language setting was put back to English.'),
    ('counter-repaired', 'changed', False, "The save and its garage file didn't quite match, which Spec II allows, so they were matched up."),
    ('garage-key', 'changed', False, 'A damaged entry in the garage file was put right.'),
    ('photo-exists', 'changed', True, 'The Z-tune card already had some of these photos or films, so they were left as they are.'),
    ('slide-exists', 'changed', False, "The Z-tune card has its own slide show list, so Spec II's wasn't copied."),
    ('card-has-file', 'changed', True, 'The card already had some of these, so they were left as they are.'),
    ('no-icon', 'changed', False, 'The save had no icon, so the new one has none.'),
    # (this script alone: the launcher turns the Arcade cheat on instead)
    ('arcade-open', 'changed', False, 'Spec II has every Arcade car and track open; Z-tune opens what the save has earned.'),
)


class Report:
    """the lines for the player: {code, kind, text, count, items}"""

    def __init__(s): s.rows = {}

    def add(s, code, item=None, key=None, n=1, text=None):
        """item: a name for the list. key: what is counted, once however often it is added; without one, n"""
        row = s.rows.setdefault(code, {'keys': set(), 'items': set(), 'more': 0, 'text': None})
        if item:
            row['items'].add(item)
        if key is None:
            row['more'] += n
        else:
            row['keys'].add(key)
        row['text'] = text or row['text']

    def list(s, image=False):
        assert set(s.rows) <= {line[0] for line in LINES}
        out = []
        for code, kind, counted, text in LINES:
            row = s.rows.get(code)
            if row is None or (image and code.endswith('-needs-disc')):
                continue
            out.append({'code': code, 'kind': kind, 'text': row['text'] or text,
                        'count': len(row['keys']) + row['more'] if counted else 0, 'items': sorted(row['items'])})
        return out


class Converter:
    def __init__(s, ids, image=False):
        s.ids, s.report = ids, Report()
        s.image = image           # the player's Spec II disc is set up in Z-tune
        s.uses_ztune = False      # the converted save holds something only Z-tune has
        s.resume = False          # a championship to be resumed: the menu position goes with it
        s.no_favourites = False   # every favourite course was one Z-tune has not

    # ---------------------------------------------------------------- ids

    def good(s, v):
        """any 64-bit id copied: the game indexes its tables by the high word without looking (func_00443E90)"""
        if v != NONE and v >> 32 >= len(TABLES):
            s.report.add('bad-id')
            return NONE
        return v

    def car_id(s, v):
        """a car wherever it is named: the hidden cars' Z-tune keys; an ENEMY_CARS row the disc has not becomes its car"""
        if v == NONE:
            return v
        table, key = v >> 32, v & M
        if table == T_CAR:
            return s.ids.car.get(key, key)
        if table == T_ENEMY and key in s.ids.enemy:
            return s.ids.enemy[key]
        return v

    def spec_car(s, v):
        """Spec II's GENERIC_CAR key of a car id, for the colour rows"""
        if v == NONE:
            return None
        table, key = v >> 32, v & M
        if table == T_CAR:
            return key
        if table == T_ENEMY and key in s.ids.enemy:
            to = s.ids.enemy[key]
            return next((k for k, t in s.ids.car.items() if t == to), to)
        return None

    def colour(s, car, paint):
        """the two Altezzas have each other's model in Z-tune: the same paint has another number"""
        if car is None or not 0 <= paint < 256:
            return paint
        return s.ids.colour.get(car << 8 | paint, paint)

    def part(s, v, car, say):
        """a part id of a settings sheet or a wheel slot; car: Spec II's key of the car it is in"""
        if v == NONE:
            return v
        ids, table, key = s.ids, v >> 32, v & M
        if table >= len(TABLES):
            say('bad-id')
            return NONE
        slot = SLOT_NAMES[table] if table < len(SLOT_NAMES) else 'part'
        if table == T_WHEEL and key in ids.wheelnone:
            say('wheel-removed')
            return NONE
        if table == T_WHEEL and key in ids.wheelonly:
            say('wheel-needs-disc')
            return v
        if v in ids.part:
            to = ids.part[v]
            if s.image or to not in ids.partneed:
                return to
            say('part-needs-disc', slot)   # (no row without the disc: the game would build the car from another part's numbers)
            return ids.partneed[to]
        if v in ids.partdrop:
            stock = [p for p in ids.stock.get(car, ()) if p >> 32 == table]
            say('part-replaced' if stock else 'part-removed', slot)
            return stock[0] if stock else NONE
        return v

    # ---------------------------------------------------------------- one packed car (func_0043E098)

    def car(s, src, mine, count=True):
        """Spec II's 0x500 bytes -> retail's 0x4B8: three settings sheets (0x190 -> 0x178) and the same 0x50 bytes.
        count: a car the player has, whose notes are reported under `mine`"""
        out, notes, zonly = bytearray(0x4B8), [], [False]
        say = lambda code, slot=None: notes.append((code, slot))

        def checked(v):
            if v != NONE and v >> 32 >= len(TABLES):
                say('bad-id')
                return NONE
            return v

        def fitted(v, of):
            to = s.part(v, of, say)
            if to != NONE and (to & M in s.ids.wheelonly if to >> 32 == T_WHEEL else to in s.ids.zonly):
                zonly[0] = True
            return to

        first = s.spec_car(u64(src, 0))
        for k in range(3):
            sheet = bytearray(src[k * 0x190:k * 0x190 + 0x169])   # 0x169..0x177 stay zero (func_004442B8)
            if any(src[k * 0x190 + 0x16A:k * 0x190 + 0x16F]):
                say('setting-dropped')
            car = checked(u64(sheet, 0))
            spec = s.spec_car(car)
            put64(sheet, 0, s.car_id(car))
            made = checked(u64(sheet, 8))                         # the ENEMY_CARS row it was built from, or -1
            if made != NONE and made >> 32 == T_ENEMY and made & M in s.ids.enemy:
                made = NONE                                       # (a plain car's: func_00444480)
            put64(sheet, 8, s.car_id(made))
            var = checked(u64(sheet, 0x10))
            put64(sheet, 0x10, var)
            if spec in s.ids.car and var != NONE:
                put64(sheet, 0x10, T_VARIATION << 32 | (s.ids.car[spec] & M))   # a hidden car's VARIATION key is its own
            if 0 <= sheet[0x18] < 0x80:
                sheet[0x18] = s.colour(spec, sheet[0x18])
            for o in range(0x20, 0x110, 8):
                put64(sheet, o, fitted(u64(sheet, o), spec))
            out[k * 0x178:k * 0x178 + 0x169] = sheet
        out[0x468:0x4B8] = src[0x4B0:0x500]                        # wheels, current sheet, parts owned, wear
        for o in range(0x468, 0x488, 8):
            put64(out, o, fitted(u64(out, o), first))
        sheet = s32(out, 0x488)
        if not 0 <= sheet <= 2:                                    # (func_0043E2E8 does not check)
            say('bad-id')
            put32(out, 0x488, min(max(sheet, 0), 2))
        if count:
            name = s.ids.named(first)
            s.uses_ztune = s.uses_ztune or zonly[0]
            for code, slot in notes:
                item = name if slot is None else slot if not name else '%s: %s' % (name, slot)
                s.report.add(code, item, None if code == 'bad-id' else mine)
        return bytes(out)

    # ---------------------------------------------------------------- the data file, section by section

    def common(s, src, out):
        out[0x10:0x90] = src[0x10:0x90]                # name .. withdrawnGT4p: the same words (func_0043B168)
        out[0x90] = min(src[0x94], 2)                  # met_type
        out[0xA4:0x224] = src[0xE8:0x268]              # B-spec experience
        # the online account and its password stay (and the entrance server's port and the like); its address field holds
        # Spec II's settings string instead
        address = src[0x39B54:0x39B94].split(b'\0')[0]
        if any(src[0x95:0xD5]) or any(src[0x39B94:0x39BD8]) or (address and not settings_text(address)):
            s.report.add('online')

    def diary(s, src, out):
        a, b = SPECII.diary, ZTUNE.diary
        n = min(max(s32(src, a), 0), 2922)
        block = bytearray(0xB6B0)
        put32(block, 0, n)
        block[4:4 + 16 * n] = src[a + 4:a + 4 + 16 * n]
        block[0xB6A4:0xB6A8] = src[a + 0xB6A4:a + 0xB6A8]     # today
        for i in range(n):
            e = 4 + 16 * i
            kind, v = block[e], u64(block, e + 8)
            if not 1 <= kind <= 8 or v == NONE:                # (a day with nothing on it holds stack leftovers)
                continue
            table, key = v >> 32, v & M
            if table >= len(TABLES):                           # (func_00443E90 does not check the table number)
                s.report.add('bad-id')
                put64(block, e + 8, T_RACE << 32 | 0xFFFFFFF0)
            elif table in (T_CAR, T_ENEMY):
                if kind in (1, 2):   # got or sold a car: the diary names it from the car's own row; the paint is at +1
                    car = s.ids.enemy.get(key, s.ids.diarycar.get(key)) if table == T_ENEMY else None
                    if car is not None:
                        block[e + 1] = s.colour(next((k for k, t in s.ids.car.items() if t == car), car), block[e + 1])
                        put64(block, e + 8, car)
                    else:
                        block[e + 1] = s.colour(s.spec_car(v), block[e + 1])
                        put64(block, e + 8, s.car_id(v))
                else:
                    put64(block, e + 8, s.car_id(v))
            elif table == T_RACE and key in s.ids.racekey:
                to = s.ids.racekey[key]
                if to == 0xFFFFFFF0:
                    s.report.add('diary', s.ids.titles.get(s.ids.racekey_label.get(key, '')), i)
                put64(block, e + 8, T_RACE << 32 | to)
            elif table == T_COURSE and key in s.ids.course:
                s.report.add('diary', s.ids.course_names.get(s.ids.course[key]), i)
                put64(block, e + 8, T_COURSE << 32 | s.ids.course[key])
            elif table == T_WHEEL and not s.image and (key in s.ids.wheelonly or key in s.ids.wheelnone):
                s.report.add('diary', key=i)
        out[b:b + 0xB6B0] = block

    def records(s, src):
        """the 1000 garage records (func_00434D80): {index: bytearray}"""
        records = []
        for i in range(SLOTS):
            r = bytearray(src[SPECII.records + 32 * i:SPECII.records + 32 * i + 32])
            car, w, o = s.good(u64(r, 0)), u64(r, 8), u64(r, 0x18)
            spec = s.spec_car(car)
            occupied = w & 1
            paint = w >> 2 & 0x7F
            if spec is not None and occupied:
                name = s.ids.named(spec)
                if spec not in s.ids.speciicar:
                    s.report.add('unknown-car', key=i)
                if spec in s.ids.carneed:
                    s.report.add('car-needs-disc', name, i)
                    if i == s32(src, SPECII.tail):
                        s.report.add('driving-needs-disc', name, i)
                extra = spec in s.ids.paint and s.colour(spec, paint) >= s.ids.paint[spec]
                if extra:
                    s.report.add('paint-needs-disc', name, i)
                s.uses_ztune = s.uses_ztune or s.ids.ztune_car(spec) or extra
            if occupied and (o >> 10) & 0x7F != 127:
                s.report.add('race-numbers', s.ids.named(spec), i)
            put64(r, 0, s.car_id(car))
            w &= (1 << 45) - 1                        # bits 45..63: Z-tune's driving aids mark
            w = w & ~(0x7F << 2) | (s.colour(spec, paint) & 0x7F) << 2
            put64(r, 8, w)
            put64(r, 0x18, o & 0xFFFFFFFF000003FF)    # the recency rank stays; the race number goes
            records.append(r)
        return records

    def garage(s, save, out):
        """records, tail, riding car (in the data file) and the whole `garage` file; -> (garage bytes, credits)"""
        src, records = save.payload, s.records(save.payload)
        tail = bytearray(src[SPECII.tail:SPECII.tail + 0x1C])
        riding, key = s32(tail, 0), u32(tail, 4)
        if not -1 <= riding < SLOTS:
            s.report.add('bad-id')
            riding = -1
            put32(tail, 0, M)

        # the index block: money, counters, key, stamps (func_001CE868)
        index = bytearray(dec_index(save.garage[:0x40], key, True))
        if u32(index, 0x38) != key:
            if any(index[8:0x2C]):   # (never written by the game: not zero means the key was wrong)
                raise SaveError("The save's garage file does not belong to its data file (they are from different saves).")
            put32(index, 0x38, key)
            s.report.add('garage-key')
        a, b, counter = u32(index, 0x2C), u32(index, 0x30), u32(tail, 0x18)
        if counter != a and counter != b:           # Spec II forgives this at load (beta 0x1ABEB0); GT4 does not
            put32(tail, 0x18, a or b)
            s.report.add('counter-repaired')
        if not u32(index, 0x3C):
            put32(index, 0x3C, 1)
        money = struct.unpack('<q', struct.pack('<II', u32(index, 4), u32(index, 0)))[0]

        garage = bytearray(0x40) + filler(key, SLOTS * ZTUNE.slot, False)
        garage[:0x40] = enc_index_for_all(bytes(index), key)
        old_filler = None
        for i, r in enumerate(records):
            w = u64(r, 8)
            if not w & 2:                               # built from the record when first used (func_004354F8)
                continue
            at = 0x40 + i * SPECII.slot
            slot = save.garage[at:at + SPECII.slot]
            if old_filler is None:
                old_filler = filler(key, SLOTS * SPECII.slot, True)
            good = False
            if slot != old_filler[at - 0x40:at - 0x40 + SPECII.slot]:
                plain, _, crc = dec_slot(slot, key, i, True)
                good = zlib.crc32(plain[:SPECII.car]) == crc
            if good:
                car = s.car(plain[:0x500], i, count=i != riding)
                body = car + bytes(ZTUNE.slot - 8 - len(car))
                seed = (zlib.crc32(body[:ZTUNE.car]) ^ i * 0x9E3779B1) & M
                garage[0x40 + i * ZTUNE.slot:0x40 + (i + 1) * ZTUNE.slot] = enc_slot_for_all(body, key, i, seed, ZTUNE.car)
                if w & 1 and i != riding:   # the driven car is the one in the data file: its slot may be older
                    o = u64(r, 0x18)
                    put64(r, 0x18, o & 0xFFFFFFFF00000000 | oil_word(o & M, car))
            elif i != riding:
                put64(r, 8, w & ~2)
                s.report.add('car-restocked' if w & 1 else 'deleted-car-stock', s.ids.named(s.spec_car(u64(save.payload, SPECII.records + 32 * i))), i)

        for i, r in enumerate(records):
            out[ZTUNE.records + 32 * i:ZTUNE.records + 32 * i + 32] = r
        out[ZTUNE.tail:ZTUNE.tail + 0x1C] = tail
        out[ZTUNE.current:ZTUNE.current + 0x4B8] = s.car(src[SPECII.current:SPECII.current + 0x500], riding, count=riding >= 0)
        return bytes(garage), money

    def races(s, src, out):
        """768 result words, one a RACE row by ordinal (func_00430E38) -> (retail's words, modevents.ini's)"""
        words, mod = [NO_RESULT] * 768, {}
        for i in range(768):
            w = u32(src, SPECII.race + 4 * i)
            if w == NO_RESULT:
                continue
            # a licence passed by the cheat alone (gt4_cheat_licence_record, src/hal/cheats.cpp) is taken back without it
            if w & 15 == 1 and w >> 4 & 15 == 12 and w >> 28 == 0xA:
                s.report.add('licence-cheat')
            if i in s.ids.race:
                words[s.ids.race[i]] = w
            elif i in s.ids.modrace:
                code = s.ids.modrace[i]
                mod[code] = w
                # the race's label inside Z-tune's code: am_zzs2fourcylx_0001 is am_fourcyl_0001
                s.report.add('events-needs-disc', s.ids.titles.get(code[:3] + code[7:-6] + code[-5:]), i)
            elif i in s.ids.racelost:
                mod[s.ids.racelost[i]] = w
                title = s.ids.titles.get(s.ids.racelost[i])
                if title:   # (a row with no title is a test row of the disc's: nothing to tell)
                    s.report.add('events-lost', title, title)
            # (else a row that holds no race: nothing a player has)
        s.uses_ztune = s.uses_ztune or bool(mod)
        out[ZTUNE.race:ZTUNE.race + 0xC00] = pack_words(words)
        return words, mod

    def courses(s, src, out):
        """128 course record rows sorted by course, empty ones last (func_00433AA0); 4 machine test rows"""
        def cars(row):
            for j in range(10):
                o = 8 + j * 0x30 + 8
                v = s.good(u64(row, o))
                # the rankings name no car for an opponent's row, the disc's own too: it becomes the car it is
                car = s.ids.diarycar.get(v & M) if v >> 32 == T_ENEMY else None
                put64(row, o, s.car_id(v) if car is None else car)
            return row

        def times(row):
            """the times that are set, 0x30 bytes each, best first"""
            return [bytes(row[8 + j * 0x30:8 + j * 0x30 + 0x30]) for j in range(10) if u32(row, 8 + j * 0x30) != NO_TIME]

        keyed, empty = {}, []
        rows = [bytearray(src[SPECII.courses + i * 0x238:SPECII.courses + (i + 1) * 0x238]) for i in range(128)]
        for i, row in enumerate(rows):
            if s.good(u64(row, 0)) != u64(row, 0):
                rows[i] = bytearray(empty_row())                 # a course that makes no sense: nothing to keep
        moved = []
        for row in rows:
            key = u64(row, 0)
            if key == NONE:
                empty.append(row)
            elif key >> 32 == T_COURSE and (key & M) in s.ids.course:
                moved.append(row)
            else:
                keyed.setdefault(key, []).append(row)
                if key == T_COURSE << 32 | VALENCIA:
                    for _ in times(row):
                        s.report.add('course-needs-disc', s.ids.course_names.get(VALENCIA))
                        s.uses_ztune = True
        none = empty_row()[8:8 + 0x30]
        for row in moved:    # Spec II's time trial courses that GT4 has not: their records go to the course itself
            mine = times(row)
            if not mine and not any(row[0x228:0x231]):
                continue                                 # nothing on it
            course = s.ids.course[u64(row, 0) & M]
            to, name = T_COURSE << 32 | course, s.ids.course_names.get(course)
            for _ in mine:
                s.report.add('lap-record-moved', name)
            if to not in keyed:
                put64(row, 0, to)
                keyed[to] = [row]
                continue
            into = keyed[to][0]                          # the familiarity and the best points: the higher of the two
            into[0x228:0x231] = bytes(map(max, into[0x228:0x231], row[0x228:0x231]))
            if not mine:
                continue
            # as the game puts a time in (func_00433178, func_00433028): after those as fast, the eleventh falls off
            every = sorted(times(into) + mine, key=lambda e: u32(e, 0))
            for k in range(10):
                into[8 + 0x30 * k:8 + 0x30 * k + 0x30] = every[k] if k < len(every) else none
            for _ in every[10:]:
                s.report.add('lap-record-dropped', name)
        table = [r for k in sorted(keyed) for r in keyed[k]] + empty
        table = table[:128] + [bytearray(empty_row()) for _ in range(128 - len(table))]
        for row in table:    # (a hidden car's time is something only Z-tune has)
            for j in range(10):
                car = s.spec_car(s.good(u64(row, 8 + j * 0x30 + 8)))
                if u32(row, 8 + j * 0x30) != NO_TIME and car is not None and s.ids.ztune_car(car):
                    s.uses_ztune = True
        out[ZTUNE.courses:ZTUNE.courses + 0x11C00] = b''.join(bytes(cars(r)) for r in table)
        for i in range(4):
            row = bytearray(src[SPECII.machine + i * 0x238:SPECII.machine + (i + 1) * 0x238])
            put64(row, 0, s.good(u64(row, 0)))
            cars(row)
            out[ZTUNE.machine + i * 0x238:ZTUNE.machine + (i + 1) * 0x238] = row

    def licences(s, src, out):
        """125 x 0x1F8, indexed by the test's label (func_004323D0): the same on both sides"""
        data = src[SPECII.licences:SPECII.licences + 125 * 0x1F8]
        out[ZTUNE.licences:ZTUNE.licences + len(data)] = data
        for i in range(119, 125):   # missions 35 to 40, which GT4 has not
            if any(u32(data, i * 0x1F8 + k * 0x2C) != NO_TIME for k in range(10)):
                mission = 'usl0m00%02d' % (i - 84)
                title = s.ids.titles.get(mission)
                s.report.add('events-lost', title, title or mission)

    def available(s, src, out):
        """the cars and courses a player may pick: two sorted lists, -1 fill (func_0042EA18)"""
        a, b = SPECII.available, ZTUNE.available
        cars = [s.good(v) for v in struct.unpack_from('<1024Q', src, a)]
        cars = {s.car_id(v) for v in cars if v != NONE}
        cars |= {T_CAR << 32 | k for k in s.ids.carlist}
        courses = set()
        for v in struct.unpack_from('<128Q', src, a + 0x2000):
            v = s.good(v)
            if v == NONE:
                continue
            if (v >> 32) in (0, T_COURSE) and (v & M) in s.ids.course:
                s.report.add('course-dropped', s.ids.course_names.get(v & M), v & M)
                continue
            courses.add(v)
        if len(cars) > 1024 or len(courses) > 128:
            s.report.add('list-full', n=max(len(cars) - 1024, 0) + max(len(courses) - 128, 0))
        cars, courses = sorted(cars)[:1024], sorted(courses)[:128]
        struct.pack_into('<1024Q', out, b, *cars + [NONE] * (1024 - len(cars)))
        struct.pack_into('<128Q', out, b + 0x2000, *courses + [NONE] * (128 - len(courses)))
        out[b + 0x2400:b + 0x2404] = src[a + 0x2400:a + 0x2404]

    def favourites(s, src, out, a, b, courses):
        """capacity 30, a count and 32 ids (func_004303F8)"""
        n, ids = min(max(s32(src, a + 4), 0), 32), []
        for i in range(n):
            v = s.good(u64(src, a + 8 + 8 * i))
            if not courses:
                v = s.car_id(v)
            elif v != NONE and (v & M) in s.ids.course:
                v = T_COURSE << 32 | s.ids.course[v & M]
                s.report.add('favourite-course', s.ids.course_names.get(v & M), v & M)
            if courses and v != NONE and (v >> 32 not in (0, T_COURSE) or v & M not in s.ids.arcourse):
                s.report.add('favourite-course-dropped', s.ids.course_names.get(v & M), v & M)
                v = NONE
            if v != NONE and v not in ids:
                ids.append(v)
        ids = ids[:30]
        if courses and n and not ids:
            s.no_favourites = True
        put32(out, b, 30)
        put32(out, b + 4, len(ids))
        struct.pack_into('<32Q', out, b + 8, *ids + [NONE] * (32 - len(ids)))

    def presents(s, src, out):
        """the prize cars already given: a bit a row of the script's list (func_00439D98)"""
        have = {i for i in range(29 * 32) if src[SPECII.presents + i // 8] >> (i % 8) & 1}
        give = {s.ids.present[i] for i in have if i in s.ids.present}
        if 164 in have and 165 in have:     # missions 1-5 and 6-10: retail's one prize for 1-10
            give.add(164)
        for i in sorted(have & s.ids.prizediff):
            s.report.add('prizes', key=i)
        # (a bit with no home: a prize GT4 does not give. A car won with it is in the garage)
        for i in give:
            out[ZTUNE.presents + i // 8] |= 1 << (i % 8)

    def series(s, src, out):
        """the championship left half way (func_00119BD8): 0x88 bytes"""
        a = SPECII.series
        block = bytearray(src[a:a + 0x88])
        label = bytes(block[:32]).split(b'\0')[0].decode('latin-1')
        title = s.ids.titles.get(label)
        if label or block[0x20]:
            to = s.ids.racename.get(label)
            if to is None or s.ids.serieslen.get(label):
                why = "Z-tune doesn't have it" if to is None else 'it has a different number of races in Z-tune'
                if block[0x20]:
                    s.report.add('championship-cleared', title, text='Your %s has to be started again, because %s.'
                                 % ('%s championship in progress' % title if title else 'championship in progress', why))
                return
            if to != label:
                block[:32] = to.encode('latin-1')[:32].ljust(32, b'\0')
        s.resume = block[0x20] != 0
        rivals = False
        for i in range(6):               # the player's car, then five opponents' ENEMY_CARS ids
            o = 0x28 + 16 * i
            car = s.good(u64(block, o))
            paint = s32(block, o + 8)
            spec = s.spec_car(car)
            put32(block, o + 8, s.colour(spec, paint))
            if spec is not None and block[0x20] and s.ids.ztune_car(spec):
                s.uses_ztune = True
            if i and car != NONE and car >> 32 == T_ENEMY and car & M in s.ids.rival:
                rivals = True            # Spec II's own tuned rival: Z-tune copies its row from the disc (func_00444690)
                put64(block, o, car)
            else:
                put64(block, o, s.car_id(car))
        # Spec II's own series (Z-tune's label for it) is there only with the disc: without it the game drops the championship
        if block[0x20] and b'zzs2' in bytes(block[:32]).split(b'\0')[0]:
            s.report.add('championship-needs-disc', title)
            s.uses_ztune = True
        if rivals and block[0x20]:
            s.report.add('rivals-needs-disc', title)
            s.uses_ztune = True
        out[ZTUNE.series:ZTUNE.series + 0x88] = block
        if block[0x20] and u32(src, 0x39D54) > 1:                  # LAN_auto_machine_num: the lap multiplier
            s.report.add('championship-laps', title)

    def used_cars(s, src, out):
        """the week's sold cars are places in Spec II's own lots: only the week stays (func_0043B608)"""
        if any(src[SPECII.used:SPECII.used + 32]):
            s.report.add('used-cars')
        out[ZTUNE.used + 32:ZTUNE.used + 36] = src[SPECII.used + 32:SPECII.used + 36]

    def options(s, src, out):
        """the options (func_004374A8) and the menu position; offsets here are into retail's 0x1600 bytes"""
        a = SPECII.options
        o = bytearray(0x1600)
        put32(o, 0, 0x11C0)                                # the raw part's size
        o[4:0x10F4] = src[a + 4:a + 0x10F4]
        o[0x10D4:0x10DC] = bytes(8)                        # run_with_enemies, license MT: professional_control in Spec II
        o[0x10F4:0x119C] = src[a + 0x10FC:a + 0x11A4]      # past strict_judgment and display_license_bestline
        o[0x11C0:0x15FC] = src[a + 0x1230:a + 0x166C]      # zone, controllers, LAN, network, event, logger flags
        flags = u32(o, 0x1138)
        put32(o, 0x10C0, 1 if flags & 0x80 else 0)         # Spec II keeps AT/MT in race_display_car_name
        # fields Spec II uses for something else get a fresh GT4 save's values (read from one: narration 1,
        # race_display 0x3FA so the car name bit on, LAN_auto_machine_num 1)
        put32(o, 0x10AC, 1)
        put32(o, 0x1138, flags | 0x80)
        put32(o, 0x1334, 1)
        if not u32(o, 0x10F4):
            put32(o, 0x10F4, 2)                            # split_race_laps: the default (func_004363A0)
        if u32(o, 0x1154):                                 # special_arcade_tuner: any takes GT Mode off GT4's title page
            put32(o, 0x1154, 0)
            s.report.add('arcade-tuner')
        if u32(o, 0x11C0) != 2:                            # game_zone: US, the disc's only car list and scripts
            put32(o, 0x11C0, 2)
            s.report.add('game-zone')
        if u32(o, 4) != 1:                                 # language: the only one the US disc has texts for
            put32(o, 4, 1)
            s.report.add('language')
        if s.no_favourites:                                # limit_favorite_course_only with no course left
            put32(o, 0x10E4, 0)
        # what only the beta has: professional controls, strict penalties, the licence test's racing line
        if u32(src, a + 0x10D4) or u32(src, a + 0x10D8):
            s.report.add('options-dropped', 'Professional controls')
        if u32(src, a + 0x10F4):
            s.report.add('options-dropped', 'Strict penalties')
        if u32(src, a + 0x10F8) != 1:
            s.report.add('options-dropped', 'Licence test racing line setting')
        if u32(src, 0x39D54) > 1 and not out[ZTUNE.series + 0x20]:  # LAN_auto_machine_num (else the championship's own line)
            s.report.add('lap-multiplier')
        text = settings_text(src[a + 0x11A4:a + 0x11E4])
        if text:
            v = [int(x.partition('=')[2]) for x in text.split(';')]
            for on, name in ((v[0] > 0 and v[0] & 1, 'Random prize cars'), (v[0] > 0 and v[0] & 2, 'Random tracks'),
                             (v[1] != -1 or v[2] != -1 or v[3] != -1, 'Stability and traction overrides'),
                             (v[5] != 1, 'Owned car marks'), (v[6] != 1, 'Video mode'), (v[7] != 8, 'Race cameras'),
                             (v[8] != -1, 'Gauge'), (v[9] != 2, 'Transmission volume')):
                if on:
                    s.report.add('spec2-settings', name)
        out[ZTUNE.options:ZTUNE.options + 0x1600] = o
        s.resume = s.resume and 0 <= s32(src, SPECII.menu + 0x40) <= 0x100   # (a stack was saved)
        if s.resume:   # project, page and menu stack: resuming the championship needs them (loadMenuStack)
            out[ZTUNE.menu:ZTUNE.menu + 0x144] = src[SPECII.menu:SPECII.menu + 0x144]
        else:
            put32(out, ZTUNE.menu + 0x40, M)               # no saved menu position (func_0042FB48)


SETTINGS_FORM = ';'.join(k + r'=-?[0-9]{1,4}' for k in 'r o u t as so vm c g tm'.split())


def settings_text(raw):
    """Spec II's settings string, only if it is exactly of its own form (the field was an online address in the beta)"""
    text = raw.split(b'\0')[0].decode('latin-1')
    return text if re.fullmatch(SETTINGS_FORM, text) else ''


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def oil_word(word, car):
    """a record's +0x18 with its car's oil, as gt4_oil_keep writes it (src/game/runtime/vspec_car.c): func_003437F0 is
    the share of the oil used (6,000,000 m is worn out, a new engine's starts 300,000 below zero), 0 if wear is off"""
    oil, locked = struct.unpack_from('<f', car, 0x4A0)[0], car[0x4AC]
    n = 0
    if not locked:
        if oil < 0:
            oil = f32(oil + 300000.0)
        used = min(f32(oil / 6000000.0), 1.0)
        if used >= 0:                                          # (false for a value that is no number)
            n = int(f32(f32(used * 100.0) + 0.5))
    return (word & 0x3FF) | n << 10 | 0xA6 << 24


def empty_row():
    """a course record row nobody has used (func_00432EB8)"""
    entry = struct.pack('<II', NO_TIME, 0) + struct.pack('<Q', NONE) + b'--------'.ljust(32, b'\0')
    return struct.pack('<Q', NONE) + entry * 10 + struct.pack('<16I', *[NO_TIME] * 16) + bytes(16)


# the icon.sys of a GT4 save: line break, background and title
ICON_BREAK = 28
ICON_BACKGROUND = struct.pack('<I', 128) + struct.pack('<4I', 76, 76, 76, 255) * 4     # 0x0C..0x50
ICON_TITLE = 'ＧＲＡＮ　ＴＵＲＩＳＭＯ　４Ｇａｍｅ　ｄａｔａ'.encode('cp932').ljust(68, b'\0')   # 0xC0..0x104


def plain_icon_sys():
    """for a save without one: GT4's lights and its three icon names"""
    d = bytearray(964)
    d[:4] = b'PS2D'
    light = [0, -0.70710677, -0.70710677, 1, 0.5, -0.5, -0.70710677, 1, -0.5, -0.5, -0.70710677, 1,
             0.25, 0.25, 0.25, 1, 0.25, 0.25, 0.25, 1, 0.25, 0.25, 0.25, 1] + [f32(25 / f32(255))] * 3 + [1]
    struct.pack_into('<%df' % len(light), d, 0x50, *light)
    for at in (0x104, 0x144, 0x184):
        d[at:at + 9] = b'icon0.ico'
    return d


def icon_sys(src):
    d = bytearray(src) if src is not None and len(src) == 964 else plain_icon_sys()
    struct.pack_into('<H', d, 6, ICON_BREAK)
    d[0x0C:0x50] = ICON_BACKGROUND
    d[0xC0:0x104] = ICON_TITLE
    return bytes(d)


def mod_ini(mod):
    """modevents.ini, the form hal::ModEventsSave writes (src/hal/mod_events.cpp)"""
    text = "; Results of the mod events (the events folder), by race. Written with the game's saves.\r\n[results]\r\n"
    text += ''.join('%s=%08X\r\n' % (code, mod[code]) for code in sorted(mod))
    return (text + '[prizes]\r\nspecii=1\r\n').encode('ascii')


def card_leftovers(card):
    """what stays on the Spec II card: replays (with the demo ones), ghosts, the replay list, other saves of the game's. The
    photos, films and slide show list are the launcher's converter's (SpecIIPhotos.cs)"""
    replays = ghosts = lists = others = 0
    for name in os.listdir(card):
        if not name.upper().startswith('BASCUS-97436') or not os.path.isdir(os.path.join(card, name)):
            continue
        rest = name[12:].upper()
        kind = rest[0] if len(rest) == 8 else ' '
        if rest in ('GAMEDATA', 'LSTSLIDE') or kind in ('P', 'F'):
            continue
        if rest == 'LSTRPLAY':
            lists += 1
        elif kind in ('R', 'D'):
            replays += 1
        elif kind == 'B':
            ghosts += 1
        else:
            others += 1
    return replays, ghosts, lists, others


def convert_save(save, ids, image=False):
    """a loaded Spec II save -> ({path in the card folder: bytes}, report, summary); writes nothing. image: the player's
    Spec II disc is set up in Z-tune. The card's photos and films are the launcher's converter's alone."""
    c, src = Converter(ids, image), save.payload
    out = bytearray(ZTUNE.payload)
    c.common(src, out)
    c.diary(src, out)
    garage, money = c.garage(save, out)
    words, mod = c.races(src, out)
    c.courses(src, out)
    c.licences(src, out)
    c.available(src, out)
    c.favourites(src, out, SPECII.fav_cars, ZTUNE.fav_cars, False)
    c.favourites(src, out, SPECII.fav_courses, ZTUNE.fav_courses, True)
    c.presents(src, out)
    c.series(src, out)
    c.used_cars(src, out)
    c.options(src, out)
    c.report.add('arcade-open')
    if save.card is None:
        c.report.add('card-not-read')
    else:
        replays, ghosts, lists, others = card_leftovers(save.card)
        if others:
            c.report.add('other-saves', n=others)
        if replays:
            c.report.add('stays-behind', 'Replays', n=replays)
        if ghosts:
            c.report.add('stays-behind', 'Ghosts', n=ghosts)
        if lists:
            c.report.add('stays-behind', 'Replay play list', n=0)
    struct.pack_into('<IiII', out, 0, 0xFF60BAD3, -(ZTUNE.game - 0x10), zlib.crc32(out[0x10:ZTUNE.game]), 0)

    folder = ZTUNE.name + '/'
    files = {folder + ZTUNE.name: enc_main(bytes(out), save.k0, False), folder + 'garage': garage}
    files[folder + 'icon.sys'] = icon_sys(save.icon_sys)
    if save.icon is not None:
        files[folder + 'icon0.ico'] = save.icon
    else:
        c.report.add('no-icon')
    files['modevents.ini'] = mod_ini(mod)
    total = summary(src, ids, money, words, image)
    total['uses_ztune'] = c.uses_ztune
    # where the two games' GT Mode totals come out differently
    won = lambda i: u32(src, SPECII.race + 4 * i) >> 4 & 15 == 0
    z = set(ids.countz)
    if sum(map(won, ids.count2)) * len(ids.countz) != sum(won(i) for i, to in ids.race.items() if to in z) * len(ids.count2):
        c.report.add('completion')
    if total['aspec_specii'] != total['aspec_ztune']:
        c.report.add('aspec', text='Your A-spec points will show as {:,} instead of {:,}: Z-tune counts some different races.'
                     .format(total['aspec_ztune'], total['aspec_specii']))
    return files, c.report.list(image), total


def summary(src, ids, money, ztune_words, image=False):
    riding, car = s32(src, SPECII.tail), ''
    cars = sum(u64(src, SPECII.records + 32 * i + 8) & 1 for i in range(SLOTS))
    key = None
    if 0 <= riding < SLOTS:
        v = u64(src, SPECII.records + 32 * riding)
        if v != NONE and v >> 32 == T_CAR:
            key = v & M
        elif v != NONE and v >> 32 == T_ENEMY and v & M in ids.enemy:
            to = ids.enemy[v & M]
            key = next((k for k, t in ids.car.items() if t == to), to)
        car = ids.named(key)
    words = [u32(src, SPECII.race + 4 * i) for i in range(768)]
    points = lambda w, rows: sum(w[i] >> 16 & 255 for i in rows if w[i] != NO_RESULT)
    records = sum(u64(src, SPECII.courses + i * 0x238) != NONE and u32(src, SPECII.courses + i * 0x238 + 8 + j * 0x30) != NO_TIME
                  for i in range(128) for j in range(10))
    # with the disc Z-tune adds Spec II's own events and its missions 35 to 40, whose words are in modevents.ini
    extra = list(ids.modrace) + [i for i, label in ids.racelost.items() if label.startswith('usl0m')] if image else []
    return {'car_key': key, 'car_driven': car, 'credits': money, 'cars': cars,
            'days': min(max(u32(src, SPECII.diary + 0xB6A4) - FIRST_DAY + 1, 0), 0x7FFFFFFF),   # (a new game is on day 1)
            'licences_passed': sum(w & 15 == 1 and 9 <= w >> 4 & 15 <= 12 for w in words),
            # as the Status page shows: first places among the finishing-position counts at 0x5C (func_0043AFF0)
            'races_won': max(s32(src, 0x60), 0),
            'lap_records': records,
            'aspec_specii': points(words, ids.count2),
            'aspec_ztune': points(ztune_words, ids.countz) + points(words, extra)}


def inside(path, folder):
    return path == folder or path.startswith(folder.rstrip(os.sep) + os.sep)


def write_card(files, out_dir, sources=()):
    """write a new card folder; an existing save is never written over, nothing goes into the save or card read from.
    sources: the folder given, the save folder found in it"""
    def real(p):
        p = os.path.normcase(os.path.realpath(p))
        return p.lower() if sys.platform == 'darwin' else p

    try:
        out = real(out_dir) if out_dir else ''
    except (OSError, ValueError):
        out = ''
    if not out or os.path.isfile(out):
        raise SaveError("That folder can't be used for the new memory card.")
    if sources:
        given, save = (real(p) for p in sources)
        card = os.path.dirname(save) if os.path.basename(save).lower() == SPECII.name.lower() else save
        if inside(out, given) or inside(out, save) or out == card:
            raise SaveError('The new save cannot go into the save or memory card it is made from.')
    if os.path.exists(os.path.join(out_dir, ZTUNE.name)):
        raise SaveError('That memory card already holds a GT4 save: it is not written over.')
    if os.path.exists(os.path.join(out_dir, 'modevents.ini')):
        raise SaveError('That memory card already holds mod event results (modevents.ini): they are not written over.')
    made, folders = [], []
    try:
        for name, data in files.items():
            path = os.path.join(out_dir, *name.split('/'))
            folder = os.path.dirname(path)
            new = []
            while folder and not os.path.isdir(folder):
                new.append(folder)
                folder = os.path.dirname(folder)
            for folder in reversed(new):
                os.mkdir(folder)
                folders.append(folder)
            with open(path, 'xb') as f:
                made.append(path)
                f.write(data)
    except (OSError, ValueError) as e:
        for path in made:        # no half a save: take away what this call made
            try:
                os.remove(path)
            except OSError:
                pass
        for folder in reversed(folders):
            try:
                os.rmdir(folder)
            except OSError:
                pass
        raise SaveError('The new save could not be written: %s.' % (getattr(e, 'strerror', None) or e))


# ================================================================ dump: every field of either save

class Id(int):
    """a 64-bit database id (dumped as TABLE:key)"""


def id_text(v):
    if v == NONE:
        return None
    table, key = v >> 32, v & M
    name = TABLES[table] if table < len(TABLES) else 'table%d' % table
    return '%s:%s' % (name, '0x%X' % key if key >= 0x10000 else key)


class Reader:
    """reads fields and marks their bytes, so that nothing of a save is left unread"""

    def __init__(s, data):
        s.data, s.seen = data, bytearray(len(data))

    def raw(s, o, n):
        s.seen[o:o + n] = b'\1' * n
        return s.data[o:o + n]

    def get(s, o, fmt):
        v = struct.unpack('<' + fmt, s.raw(o, struct.calcsize('<' + fmt)))
        v = [x if not isinstance(x, float) or math.isfinite(x) else repr(x) for x in v]
        return v[0] if len(v) == 1 else v

    def id(s, o): return Id(s.get(o, 'Q'))

    def text(s, o, n):
        b = s.raw(o, n)
        head, _, rest = b.partition(b'\0')
        t = head.decode('latin-1')
        return t if not any(rest) else {'text': t, 'after': rest.hex()}

    def hidden(s, o, n, show):
        """a string that may hold something personal"""
        t = s.text(o, n)
        return t if show or not t else '<set>'

    def pad(s, o, n):
        """padding: nothing to show while it is zero"""
        b = s.raw(o, n)
        return b.hex() if any(b) else 0

    def unread(s):
        out, i = [], 0
        while True:
            i = s.seen.find(0, i)
            if i < 0:
                return out
            j = s.seen.find(1, i)
            j = len(s.data) if j < 0 else j
            out.append((i, j))
            i = j


PARTS = ('brake brake_controller chassis engine drivetrain gearbox suspension lsd front_tyre rear_tyre steering weight_reduction '
         'body port_polish engine_balance displacement computer na_tune turbine_kit flywheel clutch propeller_shaft muffler '
         'intercooler asm tcs wheel nitrous wing supercharger').split()          # sheet 0x20..0x108
SETTINGS = [(0x110, 'h', 'reverse_ratio'), (0x112, '6h', 'gear_ratios'), (0x11E, 'h', 'gear7'), (0x120, '4h', 'gear8_11'),
            (0x128, 'H', 'final_drive'), (0x12A, 'B', 'auto_max_speed'), (0x12B, 'B', 'pad_12b'), (0x12C, 'h', 'auto_final'),
            (0x12E, 'B', 'centre_diff'), (0x12F, '2B', 'brake_balance'), (0x131, '2B', 'downforce'), (0x133, '6B', 'turbo_row'),
            (0x139, '2B', 'camber'), (0x13B, 'B', 'pad_13b'), (0x13C, '2H', 'ride_height'), (0x140, '2B', 'toe'),
            (0x142, '2B', 'spring_rate'), (0x144, '2B', 'suspension_row'), (0x146, '8B', 'damper'), (0x14E, '2B', 'stabiliser'),
            (0x150, '6B', 'lsd_settings'), (0x156, 'B', 'tcs_level'), (0x157, '4B', 'asm_levels'), (0x15B, 'B', 'ballast'),
            (0x15C, 'b', 'ballast_position'), (0x15D, 'B', 'byte_15d'), (0x15E, 'H', 'power_multiplier'), (0x160, '2b', 'bytes_160'),
            (0x162, '4B', 'bytes_162'), (0x166, 'B', 'no_wear'), (0x167, 'B', 'nitrous_setting'), (0x168, 'B', 'tyre_size')]


def read_car(r, base, L):
    """the packed car (func_0043E098): three sheets and the tail"""
    sheets = []
    for k in range(3):
        o = base + k * L.sheet
        sheet = {'car': r.id(o), 'enemy': r.id(o + 8), 'variation': r.id(o + 0x10), 'colour': r.get(o + 0x18, 'b'),
                 'pad_19': r.pad(o + 0x19, 7)}
        for i, name in enumerate(PARTS):
            sheet[name] = r.id(o + 0x20 + 8 * i)
        for at, fmt, name in SETTINGS:
            sheet[name] = r.get(o + at, fmt)
        if L.beta:
            sheet['beta_byte_169'] = r.get(o + 0x169, 'b')
            sheet['weight_roller'] = r.get(o + 0x16A, 'B')
            sheet['suspension_extra'] = r.get(o + 0x16B, '4B')
            sheet['beta_rest'] = r.pad(o + 0x16F, 0x190 - 0x16F)
        else:
            sheet['rest'] = r.pad(o + 0x169, 0x178 - 0x169)
        sheets.append(sheet)
    t = base + 3 * L.sheet
    owned = r.raw(t + 0x24, 12)
    return {'sheets': sheets, 'wheels': [r.id(t + 8 * i) for i in range(4)], 'current_sheet': r.get(t + 0x20, 'i'),
            'owned_parts': [i for i in range(96) if owned[i // 8] >> (i % 8) & 1],
            'odometer': r.get(t + 0x30, 'I'), 'engine_wear': r.get(t + 0x34, 'f'), 'oil': r.get(t + 0x38, 'f'),
            'dirt': r.get(t + 0x3C, 'f'), 'body_wear': r.get(t + 0x40, 'f'), 'wear_off': r.get(t + 0x44, 'B'),
            'wear_pad': r.pad(t + 0x45, 11)}


def read_record(r, o, L):
    w, d, extra = r.get(o + 8, 'Q'), r.get(o + 0x10, 'Q'), r.get(o + 0x18, 'Q')
    rec = {'car': r.id(o), 'occupied': w & 1, 'has_slot': w >> 1 & 1, 'paint': w >> 2 & 0x7F, 'power_x100': w >> 9 & 0x3FFFF,
           'bits_27_31': w >> 27 & 31, 'weight': w >> 32 & 0x1FFF, 'aids_mark': w >> 45, 'day': d & 0xFFFFFF,
           'day_high': d >> 24 & 0xFF, 'odometer': d >> 32, 'recency': extra & 0x3FF, 'high_word': extra >> 32}
    if L.beta:
        rec['race_number'] = extra >> 10 & 0x7F
        rec['bits_17_31'] = extra >> 17 & 0x7FFF
    else:
        rec['bits_10_31'] = extra >> 10 & 0x3FFFFF   # Z-tune: oil at 10..16, its mark 0xA6 at 24..31
    return rec


def read_course_row(r, o, score):
    entries = []
    for j in range(10):
        e = o + 8 + j * 0x30
        entries.append({'value': r.get(e, 'f' if score else 'I'), 'date': r.get(e + 4, 'HBB'), 'car': r.id(e + 8),
                        'pass_code': r.text(e + 16, 32)})
    return {'course': r.id(o), 'entries': entries, 'splits': r.get(o + 0x1E8, '16i'), 'bspec': r.get(o + 0x228, '8B'),
            'aspec': r.get(o + 0x230, 'B'), 'pad': r.pad(o + 0x231, 7)}


def read_licence(r, o):
    slots = [{'time': r.get(o + k * 0x2C, 'I'), 'date': r.get(o + k * 0x2C + 4, 'HBB'), 'result': r.get(o + k * 0x2C + 8, 'B'),
              'pass_code': r.text(o + k * 0x2C + 9, 32), 'pad': r.pad(o + k * 0x2C + 0x29, 3)} for k in range(10)]
    return {'slots': slots, 'extra': r.get(o + 0x1B8, '16I')}


EMPTY_LICENCE = (struct.pack('<I4xB', NO_TIME, 15) + b'--------'.ljust(32, b'\0') + bytes(3)) * 10 + struct.pack('<16I', *[NO_TIME] * 16)


# the option fields, at retail's offsets (options struct: func_004363A0, accessors)
def _ints(at, names):
    return [(at + 4 * i, 'i', n) for i, n in enumerate(names.split())]


OPTION_FIELDS = (
    [(0x38930, 'I', 'size'), (0x38934, 'i', 'language'), (0x38938, 'B', 'unit_velocity'), (0x38939, 'B', 'unit_power'),
     (0x3893A, 'B', 'unit_torque'), (0x3893B, 'B', 'pad_units')]
    + _ints(0x3893C, 'wide_mode screen_adjust_h screen_adjust_v sharpness_mode monitor_type')
    + [(0x38950, '10f', 'monitor_parameters'), (0x38978, '3i', 'words_38978')]
    + _ints(0x38984, 'menu_bgm menu_bgm_volume menu_se menu_se_volume race_bgm race_bgm_volume race_se race_se_volume '
                     'replay_bgm replay_bgm_volume replay_se replay_se_volume slide_bgm_volume')
    + _ints(0x399D8, 'sound_type narration enable_ac3 auto_save race_laps tire_damage automatic_gear automatic_ghost assist_asm '
                     'assist_tcs difficulty run_with_enemies license_transmission_mt penalty_type limit_favorite_car_only '
                     'limit_favorite_course_only limit_enemies_to_favorite_car view_type view_type_2p split_race_laps '
                     'split_tire_damage split_handicap split_boost_level photo_quality photo_manual_focus photo_aspect '
                     'photo_shutter photo_professional photo_saturation photo_save_slot photo_save_method steering_assist_1p '
                     'steering_assist_2p active_steering_1p active_steering_2p replay_mode')
    + [(0x39A68, 'I', 'race_display')]
    + _ints(0x39A6C, 'replay_2p_split replay_card_slot replay_play_mode timeout_to_autodemo timeout_to_topmenu machine_role '
                     'special_arcade_tuner arcade_skip_to_favorite opening_after_autoload can_watch_ending demo_movie_interval '
                     'album_slide_effect album_slide_play_time album_card_slot ustorage_photo_quality album_transition_time')
    + [(0x39AAC, '4i', 'race_colour_correction'), (0x39ABC, '4i', 'replay_colour_correction'),
       (0x39AF0, 'i', 'game_zone')])
BETA_OPTION_FIELDS = [(0x39AA4, 'i', 'strict_judgment'), (0x39AA8, 'i', 'display_license_bestline'), (0x39B94, 'i', 'entrance_port'),
                      (0x39B98, 'i', 'use_upnp'), (0x39B9C, 'i', 'udp_bind_port_setting'), (0x39BA0, 'i', 'udp_bind_port'),
                      (0x39BA4, '13I', 'online_reserved')]
LAN_FIELDS = 'style target monitor_num monitor_x monitor_y delay_buffer host heavy player_num auto_connect auto_machine_num auto_machine_idx'.split()
NET_FIELDS = [(0x00, 's', 'nickname'), (0x40, 'i', 'use_dhcp'), (0x44, 's', 'ip'), (0x84, 's', 'netmask'), (0xC4, 's', 'gateway'),
              (0x104, 'i', 'use_auto_dns'), (0x108, 's', 'dns0'), (0x148, 's', 'dns1'), (0x188, 'i', 'use_proxy'), (0x18C, 's', 'proxy'),
              (0x1CC, 'i', 'proxy_port'), (0x1D0, 'i', 'use_auth'), (0x1D4, 's', 'string_1d4'), (0x214, 's', 'string_214'),
              (0x254, 'i', 'auto_connect')]


def beta_offset(o):
    """where retail's options offset is in the beta's payload: two words after view_type_2p, 0x84 bytes of online fields"""
    return o + 0x80 if o < 0x39A24 else o + 0x88 if o < 0x39ACC else o + 0xF0


def read_options(r, L, names):
    at = beta_offset if L.beta else lambda o: o
    opt = {name: r.get(at(o), fmt) for o, fmt, name in OPTION_FIELDS}
    for which, o in (('bgm_playlist', 0x389B8), ('slide_playlist', 0x391C8)):
        o = at(o)
        opt[which] = {'count': r.get(o, 'I'), 'current': r.get(o + 4, 'h'), 'mode': r.get(o + 6, 'B'), 'empty': r.get(o + 7, 'B'),
                      'seed': r.get(o + 8, 'h'), 'pad': r.pad(o + 10, 6),
                      'entries': [r.get(o + 0x10 + 16 * i, 'QBBbbI') for i in range(128)]}
    if L.beta:
        for o, fmt, name in BETA_OPTION_FIELDS:
            opt[name] = r.get(o, fmt)
        address = r.raw(0x39B54, 0x40)
        opt['specii_settings'] = settings_text(address) or ('<set>' if any(address) else '')
        opt['pad_body'] = r.pad(0x39BD8, 8)
    else:
        opt['reserved'] = r.pad(0x39ACC, 0x24)
    opt['pad_zone'] = r.pad(at(0x39AF4), 12)
    pads = []
    for p in (0, 1):
        o = at(0x39B00 + 0x60 * p)
        pads.append({'preset': r.get(o, 'b'), 'axis': r.get(o + 1, 'b'), 'unassigned': r.get(o + 2, '9b'), 'bytes_b': r.get(o + 0xB, '2b'),
                     'buttons': r.get(o + 0xD, '16b'), 'vibration': r.get(o + 0x1D, 'b'), 'marker': r.pad(o + 0x1E, 2),
                     'wheel_gtforce': r.get(o + 0x20, '11b'), 'pad_2b': r.pad(o + 0x2B, 1), 'wheel_2': r.get(o + 0x2C, '21b'),
                     'pad_41': r.pad(o + 0x41, 3), 'wheel_dfp': r.get(o + 0x44, '25b'), 'pad_5d': r.pad(o + 0x5D, 3)})
    opt['controllers'] = pads
    o = at(0x39BC0)
    lan = {'machine_name': r.text(o, 0x40) if names else r.hidden(o, 0x40, False), 'style': r.get(o + 0x40, 'i'),
           'target_name': r.text(o + 0x44, 0x40) if names else r.hidden(o + 0x44, 0x40, False)}
    for i, name in enumerate(LAN_FIELDS[2:]):
        lan[name] = r.get(o + 0x84 + 4 * i, 'i')
    opt['lan'] = lan
    o = at(0x39C6C)
    opt['network'] = {name: r.hidden(o + k, 0x40, names) if fmt == 's' else r.get(o + k, 'i') for k, fmt, name in NET_FIELDS}
    opt['network_pad'] = r.pad(o + 0x258, 8)
    opt['event_name'] = r.hidden(at(0x39ECC), 0x40, names)
    opt['arcade_time_limit'] = r.get(at(0x39F0C), 'h')
    opt['event_rest'] = r.pad(at(0x39F0E), 14)
    opt['logger_flags'] = r.get(at(0x39F1C), '5B')
    opt['pad_flags'] = r.pad(at(0x39F21), 11)
    opt['slack'] = r.pad(at(0x39F2C), 4)
    return opt


def read_payload(data, L, names):
    r = Reader(data)
    d = {'header': {'magic': r.get(0, 'I'), 'length': r.get(4, 'i'), 'crc': r.get(8, 'I'), 'word_c': r.get(12, 'I')}}
    c = {'name': r.text(0x10, 32) if names else r.hidden(0x10, 32, False), 'password_local': r.hidden(0x30, 8, False),
         'last_entry_name': r.text(0x38, 16) if names else r.hidden(0x38, 16, False), 'score': r.get(0x48, 'q'),
         'prize_money': r.get(0x50, 'q'), 'prize_cars': r.get(0x58, 'i'), 'places': r.get(0x5C, '7i'),
         'aspec_distance': r.get(0x78, 'q'), 'bspec_distance': r.get(0x80, 'q'), 'withdrawn_gt3': r.get(0x88, 'i'),
         'withdrawn_gt4p': r.get(0x8C, 'i')}
    if L.beta:
        c['withdrawn_gt4'] = r.get(0x90, 'i')
        c['met_type'] = r.get(0x94, 'B')
        for name, o in (('online_name', 0x95), ('online_password', 0xB5)):
            c[name] = '<masked>' if any(r.raw(o, 32)) else ''
        c['unused'] = r.pad(0xD5, 0x13)
        c['bspec_experience'] = r.get(0xE8, '192H')
        c['pad'] = r.pad(0x268, 8)
    else:
        c['met_type'] = r.get(0x90, 'B')
        c['unused'] = r.pad(0x91, 0x13)
        c['bspec_experience'] = r.get(0xA4, '192H')
        c['pad'] = r.pad(0x224, 12)
    d['common'] = c

    o = L.diary
    count = r.get(o, 'i')
    n = min(max(count, 0), 2922)
    entries = []
    for i in range(n):
        e = o + 4 + 16 * i
        entries.append({'type': r.get(e, 'B'), 'b1': r.get(e + 1, 'B'), 'b2': r.get(e + 2, 'B'), 'b3': r.get(e + 3, 'B'),
                        'value': r.get(e + 4, 'I'), 'id': r.id(e + 8)})
    d['diary'] = {'count': count, 'entries': entries, 'unused': r.pad(o + 4 + 16 * n, 16 * (2922 - n)),
                  'today': r.get(o + 0xB6A4, 'i'), 'pad': r.pad(o + 0xB6A8, 8)}

    template = struct.pack('<QQQQ', NONE, 0, 0, 0x1FFFF if L.beta else 0x3FF)
    records = {}
    for i in range(SLOTS):
        o = L.records + 32 * i
        if r.raw(o, 32) != template:
            records[i] = read_record(r, o, L)
    o = L.tail
    d['garage'] = {'records': records, 'empty_records': SLOTS - len(records),
                   'tail': {'riding': r.get(o, 'i'), 'key': r.get(o + 4, 'I'), 'unused': r.pad(o + 8, 16), 'counter': r.get(o + 0x18, 'I')},
                   'current_car': read_car(r, L.current, L),
                   'pad': r.pad(L.current + 3 * L.sheet + 0x50, L.race - (L.current + 3 * L.sheet + 0x50))}

    words = {i: r.get(L.race + 4 * i, 'I') for i in range(768)}
    d['race_words'] = {i: '%08X' % w for i, w in words.items() if w != NO_RESULT}

    rows, empties = [], 0
    for i in range(128):
        o = L.courses + i * 0x238
        if r.raw(o, 0x238) == empty_row():
            empties += 1
        else:
            rows.append(read_course_row(r, o, False))
    d['courses'] = {'rows': rows, 'empty_rows': empties}
    d['machine_tests'] = [read_course_row(r, L.machine + i * 0x238, i == 2) for i in range(4)]

    licences = {}
    for i in range(125):
        o = L.licences + i * 0x1F8
        if r.raw(o, 0x1F8) != EMPTY_LICENCE:
            licences[i] = read_licence(r, o)
    d['licences'] = licences
    d['licences_pad'] = r.pad(L.licences + 125 * 0x1F8, 8)

    o = L.available
    d['available'] = {'cars': [Id(v) for v in struct.unpack('<1024Q', r.raw(o, 0x2000)) if v != NONE],
                      'courses': [Id(v) for v in struct.unpack('<128Q', r.raw(o + 0x2000, 0x400)) if v != NONE],
                      'everything': r.get(o + 0x2400, 'I'), 'pad': r.pad(o + 0x2404, 12)}
    for name, o in (('favourite_cars', L.fav_cars), ('favourite_courses', L.fav_courses)):
        d[name] = {'capacity': r.get(o, 'I'), 'count': r.get(o + 4, 'i'),
                   'ids': [r.id(o + 8 + 8 * i) for i in range(32)], 'pad': r.pad(o + 0x108, 8)}
    bits = r.raw(L.presents, 0x74)
    d['presents'] = {'bits': [i for i in range(928) if bits[i // 8] >> (i % 8) & 1], 'pad': r.pad(L.presents + 0x74, 12)}
    o = L.series
    d['series'] = {'race': r.text(o, 32), 'suspended': r.get(o + 0x20, 'B'), 'next_round': r.get(o + 0x21, 'B'),
                   'last_round': r.get(o + 0x22, 'B'), 'unused': r.pad(o + 0x23, 5),
                   'drivers': [{'car': r.id(o + 0x28 + 16 * i), 'colour': r.get(o + 0x30 + 16 * i, 'i'),
                                'points': r.get(o + 0x34 + 16 * i, 'i')} for i in range(6)], 'pad': r.pad(o + 0x88, 8)}
    o = L.used
    d['used_cars'] = {'sold': [i for i in range(256) if r.raw(o, 32)[i // 8] >> (i % 8) & 1], 'week': r.get(o + 32, 'I'),
                      'pad': r.pad(o + 36, 12)}
    d['options'] = read_options(r, L, names)
    o = L.menu
    d['menu'] = {'project': r.text(o, 32), 'page': r.text(o + 32, 32), 'stack_length': r.get(o + 0x40, 'i'),
                 'stack': r.raw(o + 0x44, 0x100).rstrip(b'\0').decode('latin-1').split('\0'), 'pad': r.pad(o + 0x144, 12)}
    d['file_padding'] = r.pad(L.game, L.payload - L.game)
    d['unread'] = [[a, data[a:b].hex()] for a, b in r.unread()]
    return d


def read_garage_file(garage, key, L):
    index = dec_index(garage[:0x40], key, L.beta)
    hi, lo, *_ = struct.unpack_from('<II', index)
    out = {'money': struct.unpack('<q', struct.pack('<II', lo, hi))[0], 'unused': index[8:0x2C].hex() if any(index[8:0x2C]) else 0,
           'counter_a': u32(index, 0x2C), 'counter_b': u32(index, 0x30), 'previous_stamp': u32(index, 0x34),
           'key': u32(index, 0x38), 'stamp': u32(index, 0x3C)}
    blank = filler(key, SLOTS * L.slot, L.beta)
    slots, fillers = {}, 0
    for i in range(SLOTS):
        at = i * L.slot
        slot = garage[0x40 + at:0x40 + at + L.slot]
        if slot == blank[at:at + L.slot]:
            fillers += 1
            continue
        plain, seed, crc = dec_slot(slot, key, i, L.beta)
        if zlib.crc32(plain[:L.car]) != crc:
            slots[i] = {'readable': False, 'bytes_crc32': zlib.crc32(slot)}
            continue
        r = Reader(plain)
        car = read_car(r, 0, L)
        slots[i] = {'readable': True, 'seed': seed, 'car': car, 'rest': r.pad(3 * L.sheet + 0x50, len(plain) - 3 * L.sheet - 0x50)}
    return out, slots, fillers


def find_kind(folder):
    for L in (SPECII, ZTUNE):
        if os.path.isfile(os.path.join(save_folder(folder, L), L.name)):
            return L
    raise SaveError('There is no Spec II or GT4 save in this folder.')


def read_save(folder, names=False):
    """every field of a save of either game (ids as numbers)"""
    L = find_kind(folder)
    save = load_save(folder, L)
    d = {'game': 'Spec II' if L.beta else 'GT4', 'nonce': save.k0}
    d.update(read_payload(save.payload, L, names))
    d['index'], d['slots'], d['filler_slots'] = read_garage_file(save.garage, u32(save.payload, L.tail + 4), L)
    s = save.icon_sys
    d['icon_sys'] = None
    if s is not None and len(s) == 964:
        d['icon_sys'] = {'magic': s[:4].decode('latin-1'), 'line_break': u16(s, 6), 'background': s[0x0C:0x50].hex(),
                         'lights': s[0x50:0xC0].hex(), 'title': s[0xC0:0x104].split(b'\0')[0].decode('cp932', 'replace'),
                         'icons': [s[o:o + 64].split(b'\0')[0].decode('latin-1') for o in (0x104, 0x144, 0x184)],
                         'other': [s[4:6].hex(), s[8:12].hex(), s[0x1C4:].hex() if any(s[0x1C4:]) else 0]}
    d['icon0_ico'] = None if save.icon is None else {'size': len(save.icon), 'crc32': zlib.crc32(save.icon)}
    return d


def pretty(v):
    if isinstance(v, Id):
        return id_text(v)
    if isinstance(v, dict):
        return {str(k): pretty(x) for k, x in v.items()}
    if isinstance(v, (list, tuple)):
        return [pretty(x) for x in v]
    return v


def read_mod_ini(folder):
    """[results] of the modevents.ini beside a save folder, or in the card folder given"""
    for d in (folder, os.path.dirname(os.path.abspath(save_folder(folder, ZTUNE)))):
        path = os.path.join(d, 'modevents.ini')
        if os.path.isfile(path):
            results, section, prizes = {}, '', False
            for line in read_file(path, 'modevents.ini').decode('latin-1').splitlines():
                line = line.strip()
                if line.startswith('['):
                    section = line.strip('[]')
                elif '=' in line and not line.startswith(';'):
                    k, v = line.split('=', 1)
                    if section == 'results':
                        try:
                            results[k.strip()] = int(v, 16)
                        except ValueError:
                            pass
                    prizes |= section == 'prizes' and k.strip() == 'specii'
            return results, prizes
    return {}, False


# ================================================================ compare: did everything arrive?
# Its own reading of both saves (read_save) and its own id rules: nothing here goes through the Converter.

def first_difference(where, got, want):
    """into lists and dicts, down to the first value that differs"""
    if isinstance(got, dict) and isinstance(want, dict):
        for k in list(want) + list(got):
            if got.get(k) != want.get(k):
                return first_difference('%s.%s' % (where, k), got.get(k), want.get(k))
    if isinstance(got, list) and isinstance(want, list):
        for i, (g, w) in enumerate(zip(got, want)):
            if g != w:
                return first_difference('%s[%d]' % (where, i), g, w)
        return where + ' (length)', len(got), len(want)
    return where, got, want


class Compare:
    def __init__(s, a, b, ids, mod, image=False):
        s.a, s.b, s.ids, s.image = a, b, ids, image
        s.mod, s.prizes = mod
        s.wrong, s.left, s.changed, s.checked = [], {}, {}, 0

    def same(s, where, got, want):
        s.checked += 1
        if got != want:
            private = any(w in where for w in ('name', 'network', 'password', 'lan.'))
            where, got, want = first_difference(where, got, want)
            s.wrong.append(where if private else '%s: is %.90r, should be %.90r' % (where, pretty(got), pretty(want)))

    def lost(s, what, n=1): s.left[what] = s.left.get(what, 0) + n
    def rule(s, what, n=1): s.changed[what] = s.changed.get(what, 0) + n

    def car(s, v):
        if v != NONE and v >> 32 == T_CAR and v & M in s.ids.car:
            s.rule("hidden car under Z-tune's key")
            return s.ids.car[v & M]
        if v != NONE and v >> 32 == T_ENEMY and v & M in s.ids.enemy:
            s.rule("Spec II's own ENEMY_CARS row noted as its car")
            return s.ids.enemy[v & M]
        return v

    def paint(s, car, n):
        if car == NONE:
            return n
        key = car & M
        if car >> 32 == T_ENEMY:
            to = s.ids.enemy.get(key)
            key = next((k for k, v in s.ids.car.items() if v == to), None) if to is not None else None
        if key is not None and 0 <= n < 128 and key << 8 | n in s.ids.colour:
            s.rule('Altezza paint renumbered')
            return s.ids.colour[key << 8 | n]
        return n

    def fields(s, where, a, b, skip=()):
        """the fields both games have; -> the names only one of them has"""
        for k in a:
            if k in b and k not in skip:
                s.same('%s.%s' % (where, k), b[k], a[k])

    def car_data(s, where, a, b):
        for k, (x, y) in enumerate(zip(a['sheets'], b['sheets'])):
            w = '%s.sheet%d' % (where, k)
            own = x['car']
            s.same(w + '.car', y['car'], s.car(own))
            made = x['enemy']
            if made != NONE and made >> 32 == T_ENEMY and made & M in s.ids.enemy:
                s.rule("note of Spec II's own prize or opponent row left out")
                made = NONE
            s.same(w + '.enemy', y['enemy'], s.car(made))
            hidden = own != NONE and own >> 32 == T_CAR and own & M in s.ids.car
            s.same(w + '.variation', y['variation'],
                   T_VARIATION << 32 | s.ids.car[own & M] & M if hidden and x['variation'] != NONE else x['variation'])
            s.same(w + '.colour', y['colour'], s.paint(own, x['colour']))
            for name in PARTS:
                s.part('%s.%s' % (w, name), x[name], y[name], own)
            for _, _, name in SETTINGS:
                s.same('%s.%s' % (w, name), y[name], x[name])
            s.same(w + '.rest', y['rest'], 0)
            if x['weight_roller'] or any(x['suspension_extra']) or x['beta_rest']:
                s.lost('settings only Spec II has (%s)' % w)
        for i, (x, y) in enumerate(zip(a['wheels'], b['wheels'])):
            s.part('%s.wheels%d' % (where, i), x, y, a['sheets'][0]['car'])
        s.same(where + '.current_sheet', b['current_sheet'], min(max(a['current_sheet'], 0), 2))
        s.fields(where, a, b, skip=('sheets', 'wheels', 'current_sheet'))

    def part(s, where, x, y, car):
        if x == NONE:
            s.same(where, y, x)
        elif x >> 32 == T_WHEEL and x & M in s.ids.wheelnone:
            s.lost('wheels with no model on either disc: ' + s.ids.wheelnone[x & M])
            s.same(where, y, NONE)
        elif x >> 32 == T_WHEEL and x & M in s.ids.wheelonly:
            s.rule("wheel only Spec II has, kept (shows with its disc)")
            s.same(where, y, x)
        elif x in s.ids.part and s.ids.part[x] in s.ids.partneed and not s.image:
            s.lost('part Z-tune has only with the disc')
            s.same(where, y, s.ids.partneed[s.ids.part[x]])
        elif x in s.ids.part:
            s.rule("part under Z-tune's id")
            s.same(where, y, s.ids.part[x])
        elif x in s.ids.partdrop:
            stock = [p for p in s.ids.stock.get(car & M, []) if p >> 32 == x >> 32]
            s.lost('part Z-tune has not: ' + s.ids.partdrop[x])
            s.same(where, y, stock[0] if stock else NONE)
        else:
            s.same(where, y, x)

    def common(s):
        a, b = s.a['common'], s.b['common']
        for k in a:
            if k in ('online_name', 'online_password'):
                if a[k]:
                    s.lost('online account (never copied)')
            elif k == 'withdrawn_gt4':
                if a[k]:
                    s.lost("Spec II's GT4 import note")
            elif k == 'met_type':
                s.same('common.met_type', b[k], min(a[k], 2))
            elif k in ('unused', 'pad'):
                s.same('common.' + k, b[k], 0)
            else:
                s.same('common.' + k, b[k], a[k])

    def diary(s):
        a, b = s.a['diary'], s.b['diary']
        n = len(a['entries'])
        s.same('diary.count', b['count'], n)
        s.same('diary.today', b['today'], a['today'])
        s.same('diary.unused', b['unused'], 0)
        for i, (x, y) in enumerate(zip(a['entries'], b['entries'])):
            want = dict(x)
            v = x['id']
            if 1 <= x['type'] <= 8 and v != NONE:
                table, key = v >> 32, v & M
                if table in (T_CAR, T_ENEMY):
                    want['id'] = s.car(v)
                    if x['type'] in (1, 2):
                        to = s.ids.enemy.get(key, s.ids.diarycar.get(key)) if table == T_ENEMY else None
                        if to is None:
                            want['b1'] = s.paint(v, x['b1'])
                        else:
                            s.rule("diary car got or sold, named by its own row")
                            want['id'] = to
                            want['b1'] = s.paint(next((k for k, t in s.ids.car.items() if t == to), to), x['b1'])
                elif table == T_RACE and key in s.ids.racekey:
                    want['id'] = T_RACE << 32 | s.ids.racekey[key]
                    if s.ids.racekey[key] == 0xFFFFFFF0:
                        s.lost('diary: the name of a race Z-tune has not')
                    else:
                        s.rule("diary race under Z-tune's key")
                elif table == T_COURSE and key in s.ids.course:
                    want['id'] = T_COURSE << 32 | s.ids.course[key]
                    s.lost('diary: time trial course shown as the normal one')
                elif table == T_WHEEL and not s.image and (key in s.ids.wheelonly or key in s.ids.wheelnone):
                    s.lost('diary: a wheel that may show without a name')
            for k in want:
                s.same('diary[%d].%s' % (i, k), y[k], want[k])

    def garage(s):
        a, b = s.a['garage'], s.b['garage']
        riding = a['tail']['riding'] if -1 <= a['tail']['riding'] < SLOTS else -1
        empty = dict(car=Id(NONE), occupied=0, has_slot=0, paint=0, power_x100=0, bits_27_31=0, weight=0, aids_mark=0, day=0,
                     day_high=0, odometer=0, recency=0x3FF, high_word=0)
        for i in sorted(set(a['records']) | set(b['records'])):
            x = a['records'].get(i) or dict(empty, race_number=127, bits_17_31=0)
            y = b['records'].get(i) or dict(empty, bits_10_31=0)
            w = 'garage.record%d' % i
            slot_a, slot_b = s.a['slots'].get(i), s.b['slots'].get(i)
            good = bool(slot_a and slot_a['readable'])
            want = dict(x, car=s.car(x['car']), paint=s.paint(x['car'], x['paint']), aids_mark=0)
            if x['aids_mark']:
                s.lost('record bits 45..63')
            if x['occupied'] and x['race_number'] != 127:
                s.lost('race numbers')
            if x['has_slot'] and not good and i != riding:
                want['has_slot'] = 0
                s.lost('parts and settings of a car with no readable copy (car %d is standard again)' % i)
            for k in y:
                if k != 'bits_10_31':
                    s.same('%s.%s' % (w, k), y[k], want[k])
            s.same(w + '.slot written', bool(slot_b and slot_b['readable']), bool(x['has_slot'] and good))
            mark = 0
            if x['has_slot'] and good and slot_b and slot_b['readable']:
                s.car_data('garage.slot%d' % i, slot_a['car'], slot_b['car'])
                if x['occupied'] and i != riding:
                    car = slot_b['car']
                    oil = car['oil'] if isinstance(car['oil'], float) else 0.0
                    share = 0.0 if car['wear_off'] else min((oil + 300000 if oil < 0 else oil) / 6e6, 1.0)
                    used, mark = y['bits_10_31'] & 0x7F, y['bits_10_31'] >> 14
                    s.same(w + '.oil mark', mark, 0xA6)
                    s.same(w + '.oil percent within 1', abs(used - max(share, 0) * 100) <= 1, True)
                    continue
            s.same(w + '.oil bits', y['bits_10_31'], 0)
        for i, slot in s.b['slots'].items():
            if not slot['readable'] or i not in a['records'] or not a['records'][i]['has_slot']:
                s.same('garage.slot%d unexpected' % i, True, False)
        t, u = a['tail'], b['tail']
        s.same('garage.tail.riding', u['riding'], riding)
        s.same('garage.tail.key', u['key'], t['key'])
        s.same('garage.tail.unused', u['unused'], t['unused'])
        x = s.a['index']
        counter = t['counter']
        if counter not in (x['counter_a'], x['counter_b']):
            counter = x['counter_a'] or x['counter_b']
            s.rule('save counter repaired')
        s.same('garage.tail.counter', u['counter'], counter)
        y = s.b['index']
        for k in x:
            want = t['key'] if k == 'key' else (x[k] or 1) if k == 'stamp' else x[k]
            s.same('index.' + k, y[k], want)
        s.same('garage.pad', b['pad'], 0)
        s.car_data('garage.current', a['current_car'], b['current_car'])

    def races(s):
        a = {i: int(w, 16) for i, w in s.a['race_words'].items()}
        b = {i: int(w, 16) for i, w in s.b['race_words'].items()}
        want, mod = {}, {}
        for i, w in a.items():
            if i in s.ids.race:
                want[s.ids.race[i]] = w
                if s.ids.race[i] != i:
                    s.rule("race result at retail's row")
            elif i in s.ids.modrace:
                mod[s.ids.modrace[i]] = w
                s.rule("Spec II event's result in modevents.ini")
            elif i in s.ids.racelost:
                mod[s.ids.racelost[i]] = w
                s.lost('result of a race Z-tune has not, kept in modevents.ini: ' + s.ids.racelost[i])
            else:
                s.lost('word of a row with no race: row %d' % i)
        for i in sorted(set(want) | set(b)):
            s.same('race_word[%d]' % i, b.get(i), want.get(i))
        for code in sorted(set(mod) | set(s.mod)):
            s.same('modevents[%s]' % code, s.mod.get(code), mod.get(code))
        if mod:
            s.same('modevents prizes', s.prizes, True)

    def course_row(s, where, x, y):
        for j, (e, f) in enumerate(zip(x['entries'], y['entries'])):
            v = e['car']
            if v != NONE and v >> 32 == T_ENEMY and v & M in s.ids.diarycar:
                s.rule("a time under an opponent's row noted as its car")
                v = s.ids.diarycar[v & M]
            s.same('%s[%d].car' % (where, j), f['car'], s.car(v))
            s.fields('%s[%d]' % (where, j), e, f, skip=('car',))
        s.fields(where, x, y, skip=('course', 'entries'))

    def courses(s):
        a, b = s.a['courses']['rows'], s.b['courses']['rows']
        target = {r['course']: r for r in b}
        timed = lambda r: any(e['value'] != NO_TIME for e in r['entries'])
        none = read_course_row(Reader(empty_row()), 0, False)['entries'][0]
        want, moved = {}, []
        for x in a:
            key = x['course']
            if key == NONE:
                continue
            if key >> 32 == T_COURSE and key & M in s.ids.course:
                moved.append(x)
            else:
                want.setdefault(key, x)
        for x in moved:
            if not timed(x) and not any(x['bspec']) and not x['aspec']:
                continue
            to = T_COURSE << 32 | s.ids.course[x['course'] & M]
            s.rule('time trial records moved to the normal course')
            if to not in want:
                want[to] = x
                continue
            into = dict(want[to], bspec=[max(p, q) for p, q in zip(x['bspec'], want[to]['bspec'])], aspec=max(x['aspec'], want[to]['aspec']))
            if timed(x):
                every = sorted([e for r in (into, x) for e in r['entries'] if e['value'] != NO_TIME], key=lambda e: e['value'])
                if len(every) > 10:
                    s.lost("records slower than a course's ten best", len(every) - 10)
                into['entries'] = (every + [none] * 10)[:10]
            want[to] = into
        used = set()
        for to, x in want.items():
            y = target.get(to)
            if y is None:
                s.wrong.append('courses: no row for %s' % id_text(to))
                continue
            used.add(to)
            s.course_row('courses[%s]' % id_text(to), x, y)
        keys = [r['course'] for r in b]
        s.same('courses sorted', keys, sorted(keys))
        for y in b:
            if y['course'] != NONE and y['course'] not in used and (timed(y) or any(y['bspec']) or y['aspec']):
                s.wrong.append('courses: a row with data that the Spec II save has not: %s' % id_text(y['course']))
        for i, (x, y) in enumerate(zip(s.a['machine_tests'], s.b['machine_tests'])):
            s.same('machine%d.course' % i, y['course'], x['course'])
            s.course_row('machine%d' % i, x, y)

    def licences(s):
        a, b = s.a['licences'], s.b['licences']
        for i in sorted(set(a) | set(b)):
            s.same('licence[%d]' % i, b.get(i), a.get(i))
        for i in a:
            if i >= 119 and any(k['time'] != NO_TIME for k in a[i]['slots']):
                s.lost('missions 35-40: kept in the save, no such mission in Z-tune')

    def lists(s):
        a, b = s.a['available'], s.b['available']
        cars = {s.car(v) for v in a['cars']}
        new_game = {Id(T_CAR << 32 | k) for k in s.ids.carlist}
        added = new_game - cars
        s.rule("car open in every new Z-tune game, added", len(added))
        courses = {v for v in a['courses'] if not (v >> 32 in (0, T_COURSE) and v & M in s.ids.course)}
        if len(courses) != len(set(a['courses'])):
            s.lost('time trial courses in the course list', len(set(a['courses'])) - len(courses))
        s.same('available.cars', sorted(b['cars']), sorted(cars | new_game))
        s.same('available.cars sorted', [int(v) for v in b['cars']], sorted(set(b['cars'])))
        s.same('available.courses', [int(v) for v in b['courses']], sorted(courses))
        s.same('available.everything', b['everything'], a['everything'])
        for name in ('favourite_cars', 'favourite_courses'):
            x, y = s.a[name], s.b[name]
            want = []
            for v in x['ids'][:min(max(x['count'], 0), 32)]:
                if name == 'favourite_cars':
                    v = s.car(v)
                elif v != NONE and v & M in s.ids.course:
                    v = T_COURSE << 32 | s.ids.course[v & M]
                    s.lost('favourite time trial course shown as the normal one')
                if name == 'favourite_courses' and v != NONE and (v >> 32 not in (0, T_COURSE) or v & M not in s.ids.arcourse):
                    s.lost("favourite course Z-tune's Arcade does not have")
                    v = NONE
                if v != NONE and v not in want:
                    want.append(v)
            want = want[:30]
            s.same(name + '.capacity', y['capacity'], 30)
            s.same(name + '.count', y['count'], len(want))
            s.same(name + '.ids', [int(v) for v in y['ids']], want + [NONE] * (32 - len(want)))

    def presents(s):
        a, b = set(s.a['presents']['bits']), set(s.b['presents']['bits'])
        want = set()
        for i in a:
            if i in s.ids.present:
                want.add(s.ids.present[i])
            elif i in (164, 165) and {164, 165} <= a:
                want.add(164)
                s.rule('missions 1-5 and 6-10 as the one prize for 1-10')
            else:
                s.lost('prize note with no counterpart (bit %d)' % i)
        s.same('presents', sorted(b), sorted(want))

    def series(s):
        a, b = s.a['series'], s.b['series']
        label = a['race'] if isinstance(a['race'], str) else a['race']['text']
        if label or a['suspended']:
            to = s.ids.racename.get(label)
            if to is None or s.ids.serieslen.get(label):
                s.lost('the unfinished championship ' + label)
                empty = not b['race'] and not b['suspended'] and all(not d['car'] and not d['points'] for d in b['drivers'])
                s.same('series cleared', empty, True)
                return
        else:
            to = label
        s.same('series.race', b['race'] if isinstance(b['race'], str) else b['race']['text'], to)
        s.fields('series', a, b, skip=('race', 'drivers'))
        for i, (x, y) in enumerate(zip(a['drivers'], b['drivers'])):
            v = x['car']
            if i and v != NONE and v >> 32 == T_ENEMY and v & M in s.ids.rival:
                s.rule("Spec II's own rival kept (needs its disc)")
            else:
                v = s.car(v)
            s.same('series.driver%d.car' % i, y['car'], v)
            s.same('series.driver%d.colour' % i, y['colour'], s.paint(x['car'], x['colour']))
            s.same('series.driver%d.points' % i, y['points'], x['points'])

    def used_cars(s):
        a, b = s.a['used_cars'], s.b['used_cars']
        if a['sold']:
            s.lost('used cars marked sold this week', len(a['sold']))
        s.same('used_cars.sold', b['sold'], [])
        s.same('used_cars.week', b['week'], a['week'])

    def options(s):
        a, b = s.a['options'], s.b['options']
        fresh = {'size': 0x11C0, 'narration': 1, 'run_with_enemies': 0, 'license_transmission_mt': 0}
        for k in a:
            x = a[k]
            if k in b and k not in ('lan', 'network'):
                if k in fresh:
                    want = fresh[k]
                    if k == 'run_with_enemies' and x or k == 'license_transmission_mt' and x:
                        s.lost("Spec II's professional control setting (%s)" % k)
                elif k == 'automatic_gear':
                    want = 1 if a['race_display'] & 0x80 else 0
                elif k == 'race_display':
                    want = x | 0x80
                elif k == 'split_race_laps':
                    want = x or 2
                elif k == 'special_arcade_tuner':
                    want = 0
                    if x:
                        s.lost('the arcade tuner setting')
                elif k == 'game_zone':
                    want = 2
                elif k == 'language':
                    want = 1
                elif k == 'limit_favorite_course_only':
                    fav = s.a['favourite_courses']
                    want = 0 if fav['count'] > 0 and not s.b['favourite_courses']['count'] else x
                elif k == 'slack':
                    want = 0
                else:
                    want = x
                s.same('options.' + k, b[k], want)
            elif k == 'lan':
                for name in x:
                    want = 1 if name == 'auto_machine_num' else x[name]
                    if name == 'auto_machine_num' and x[name] > 1:
                        s.lost("Spec II's lap multiplier")
                    s.same('options.lan.' + name, b[k][name], want)
            elif k == 'network':
                for name in x:
                    s.same('options.network.' + name, b[k][name], x[name])
            elif x not in (0, '', [0] * 13):
                if k != 'display_license_bestline' or x != 1:
                    s.lost('option only Spec II has: ' + k)
        s.same('options.reserved', b['reserved'], 0)
        menu = s.b['menu']
        if s.b['series']['suspended'] and 0 <= s.a['menu']['stack_length'] <= 0x100:   # resuming it needs the menu stack
            for k in menu:
                s.same('menu.' + k, menu[k], s.a['menu'][k])
        else:
            s.same('menu (fresh)', [menu['project'], menu['page'], menu['stack_length'], menu['stack'], menu['pad']], ['', '', -1, [''], 0])
            s.lost('the place in the menus (the game starts at its top)')

    def files(s):
        a, b = s.a, s.b
        s.same('data file nonce', b['nonce'], a['nonce'])
        s.same('header', [b['header']['magic'], b['header']['length'], b['header']['word_c']], [0xFF60BAD3, -0x3A070, 0])
        s.same('unread bytes', b['unread'], [])
        s.same('file padding', [b['file_padding'], b['licences_pad']], [0, 0])
        for name in ('available', 'favourite_cars', 'favourite_courses', 'presents', 'used_cars'):
            s.same(name + '.pad', b[name]['pad'], 0)
        s.same('icon0.ico', b['icon0_ico'], a['icon0_ico'])
        x, y = a['icon_sys'], b['icon_sys']
        if x and y:
            s.same('icon.sys title', y['title'], ICON_TITLE.split(b'\0')[0].decode('cp932'))
            s.same('icon.sys line break and background', [y['line_break'], y['background']], [ICON_BREAK, ICON_BACKGROUND.hex()])
            s.fields('icon.sys', x, y, skip=('title', 'line_break', 'background'))
        else:
            s.same('icon.sys', bool(y), bool(x))

    def run(s):
        for check in (s.files, s.common, s.diary, s.garage, s.races, s.courses, s.licences, s.lists, s.presents, s.series,
                      s.used_cars, s.options):
            check()
        return s


def compare_saves(specii_dir, ztune_dir, ids, image=False):
    a, b = read_save(specii_dir, names=True), read_save(ztune_dir, names=True)
    if a['game'] != 'Spec II' or b['game'] != 'GT4':
        raise SaveError('compare wants a Spec II save, then a GT4 save.')
    return Compare(a, b, ids, read_mod_ini(ztune_dir), image).run()


# ================================================================ selftest: a made-up Spec II save through it all

def made_up_save(folder, ids):
    """a Spec II save with something in every section that the converter changes"""
    L = SPECII
    p = bytearray(L.payload)
    put64_at = lambda o, v: put64(p, o, v)
    car = lambda key: T_CAR << 32 | key
    by_label = {v: k for k, v in ids.labels.items() if k in ids.car}
    rs200, supra = by_label['altezza_rs200_98'], by_label['esso_supra_01']
    hidden_part = next(k for k in ids.part)
    dropped = next(k for k, v in ids.partdrop.items() if v == 'toyota_vsc')
    wheel = T_WHEEL << 32 | min(ids.wheelonly)
    no_model = T_WHEEL << 32 | min(ids.wheelnone)
    disc_kit = next(k for k, v in ids.part.items() if v in ids.partneed and k >> 32 == 14)
    rival, stranger = T_ENEMY << 32 | min(ids.rival), T_ENEMY << 32 | min(set(ids.enemy) - ids.rival)
    p[0x10:0x14] = b'TEST'
    put64_at(0x48, 12345)
    put32(p, 0x5C, 1)    # the Status page's counts: not finished once, first place seven times
    put32(p, 0x60, 7)
    put32(p, 0x90, 1)
    p[0x94] = 2
    p[0x95:0x97] = b'xx'
    p[0xE8:0x268] = bytes(range(256)) + bytes(range(128))

    # diary: got the Altezza, a renamed race, a time trial course, wheels
    renamed = next(k for k, v in ids.racekey.items() if v not in (0xFFFFFFF0,) and v < 0x40000000)
    entries = [(1, 0, 1, car(rs200)), (3, 0, 0, T_RACE << 32 | renamed), (8, 0, 0, T_COURSE << 32 | 179), (6, 1, 0, wheel), (0, 9, 9, 0x26DF34)]
    put32(p, L.diary, len(entries))
    for i, (kind, b1, b2, v) in enumerate(entries):
        struct.pack_into('<BBBBIQ', p, L.diary + 4 + 16 * i, kind, b1, b2, 0, 1000 + i, v)
    put32(p, L.diary + 0xB6A4, FIRST_DAY + len(entries))

    # garage: 0 is being driven, 1 has a saved slot, 2 says it has one but has not, 3 is a bought, never driven car
    for i in range(SLOTS):
        struct.pack_into('<QQQQ', p, L.records + 32 * i, NONE, 0, 0, 0x1FFFF)
    for i, (key, flags, paint) in enumerate([(rs200, 3, 0), (supra, 3, 1), (876, 3, 2), (272, 1, 0)]):
        struct.pack_into('<QQQQ', p, L.records + 32 * i, car(key), flags | paint << 2 | 35032 << 9 | 1100 << 32, 3 | 5000 << 32,
                         i | (127 if i else 55) << 10)

    def packed_car(key, part):
        c = bytearray(0x500)
        for k in range(3):
            o = k * 0x190
            struct.pack_into('<QQQB', c, o, car(key), stranger if k == 0 else NONE, T_VARIATION << 32 | 724, 0)
            for n in range(30):
                struct.pack_into('<Q', c, o + 0x20 + 8 * n, NONE)
            struct.pack_into('<Q', c, o + 0x20, part)
            struct.pack_into('<Q', c, o + 0x28, dropped)
            struct.pack_into('<Q', c, o + 0x88, disc_kit)
            struct.pack_into('<Q', c, o + 0xF0, wheel)
            struct.pack_into('<h', c, o + 0x110, 3000)
            c[o + 0x169] = 0xFF
            c[o + 0x16A] = 7 if k == 0 else 0
        struct.pack_into('<4QiI', c, 0x4B0, wheel, no_model, NONE, NONE, 1, 5)
        struct.pack_into('<IffffB', c, 0x4E0, 1234567, 11000000.0, 1500000.0, 0.25, 3000000.0, 0)
        return bytes(c)

    p[L.current:L.current + 0x500] = packed_car(rs200, hidden_part)
    key = 0x1234ABCD
    struct.pack_into('<iI16xI', p, L.tail, 0, key, 7)

    # race results: one with a home, a Spec II event's, one with no home
    counted = next(i for i in ids.count2 if ids.race.get(i) in ids.countz)
    mission = next(i for i, v in ids.racelost.items() if v == 'usl0m0035')
    words = {0: 0x00010F02, next(iter(ids.modrace)): 0x00050002, next(iter(ids.racelost)): 0x00070002, 590: 0x0000FBB1,
             counted: 0x00090002, mission: 0x000B0002}
    struct.pack_into('<768I', p, L.race, *[words.get(i, NO_RESULT) for i in range(768)])
    rows = []
    for course, value, pilot in ((10, NO_TIME, NONE), (99, NO_TIME, NONE), (179, 61234, car(supra)), (180, NO_TIME, NONE)):
        row = bytearray(empty_row())
        if course == 99:
            row[0x22A] = 5                       # familiarity on the normal course
        struct.pack_into('<Q', row, 0, T_COURSE << 32 | course)
        struct.pack_into('<IHBBQ', row, 8, value, 0 if value == NO_TIME else 2006, 0 if value == NO_TIME else 1, 0 if value == NO_TIME else 2, pilot)
        rows.append(bytes(row))
    rows += [empty_row()] * (128 - len(rows))
    p[L.courses:L.courses + 0x11C00] = b''.join(rows)
    for i in range(4):
        row = bytearray(empty_row())
        if i == 2:
            for j in range(10):
                put32(row, 8 + j * 0x30, 0)
        p[L.machine + i * 0x238:L.machine + (i + 1) * 0x238] = row
    p[L.licences:L.licences + 125 * 0x1F8] = EMPTY_LICENCE * 125
    put32(p, L.licences + 119 * 0x1F8, 50000)

    cars = sorted([car(rs200), car(876), car(supra)])
    courses = sorted(T_COURSE << 32 | k for k in (10, 99, 177, 179))
    struct.pack_into('<1024Q', p, L.available, *cars + [NONE] * (1024 - len(cars)))
    struct.pack_into('<128Q', p, L.available + 0x2000, *courses + [NONE] * (128 - len(courses)))
    for o, ids_ in ((L.fav_cars, [car(supra), car(876)]), (L.fav_courses, [T_COURSE << 32 | k for k in (180, 10, 3, 177)])):
        struct.pack_into('<II32Q', p, o, 30, len(ids_), *ids_ + [NONE] * (32 - len(ids_)))
    for i in (0, 34, 164, 165, 170, 868):
        p[L.presents + i // 8] |= 1 << (i % 8)
    series = next(k for k, v in ids.racename.items() if 'zzs2' in v and k.endswith('00'))
    struct.pack_into('<32sBBB', p, L.series, series.encode(), 1, 2, 4)
    for i in range(6):
        struct.pack_into('<Qii', p, L.series + 0x28 + 16 * i, car(rs200) if not i else rival if i == 1 else stranger, 0, 10 - i)
    p[L.used] = 2
    put32(p, L.used + 32, 3)

    o = L.options
    put32(p, o, 0x1228)
    put32(p, o + 4, 2)               # a language the US disc has no texts for
    put32(p, 0x39A5C, 0)             # narration: Spec II's "intro seen"
    put32(p, 0x39A8C, 1)             # professional control
    put32(p, 0x39AF0, 0x37A)         # race_display without the car name bit: manual
    put32(p, 0x39B0C, 100)           # tuner only the beta has
    put32(p, 0x39BE0, 6)             # game zone CN
    put32(p, 0x39D54, 3)             # lap multiplier
    p[0x39B54:0x39B94] = b'r=0;o=-1;u=-1;t=-1;as=-1;so=1;vm=1;c=8;g=-1;tm=2'.ljust(0x40, b'\0')
    p[L.menu:L.menu + 6] = b'gtmode'
    p[L.menu + 0x20:L.menu + 0x28] = b'HomeRoot'
    stack = b'TopRoot\0ExtremeHall\0hall.swf\0ExtremeHallEvents\x000\0'
    put32(p, L.menu + 0x40, len(stack))
    p[L.menu + 0x44:L.menu + 0x44 + len(stack)] = stack
    struct.pack_into('<IiI', p, 0, 0xFF60BAD3, -(L.game - 0x10), zlib.crc32(p[0x10:L.game]))

    index = bytearray(0x40)
    struct.pack_into('<II', index, 0, 0, 1510000)
    struct.pack_into('<IIIII', index, 0x2C, 8, 9, 5, key, 6)
    garage = bytearray(0x40) + filler(key, SLOTS * L.slot, True)
    garage[:0x40] = enc_index(bytes(index), key, True)
    plain = packed_car(supra, hidden_part) + bytes(L.slot - 8 - 0x500)
    garage[0x40 + L.slot:0x40 + 2 * L.slot] = enc_slot(plain, key, 1, 99, L.car, True)

    d = os.path.join(folder, L.name)
    os.makedirs(d)
    icon = bytearray(964)
    icon[:4] = b'PS2D'
    icon[0x104:0x10D] = b'icon0.ico'
    for name, data in ((L.name, enc_main(bytes(p), 0x55AA1234, True)), ('garage', bytes(garage)), ('icon.sys', bytes(icon)), ('icon0.ico', b'ico' * 9)):
        with open(os.path.join(d, name), 'wb') as f:
            f.write(data)


def selftest(ids):
    fails = []

    def check(what, ok):
        if not ok:
            fails.append(what)

    check('Mersenne Twister', words_of(mt_bytes(5489, 2)) == (3499211612, 581869302))
    for beta in (False, True):
        data = bytes((i * 37 + 11) & 0xFF for i in range(4088))
        check('data file cipher', dec_main(enc_main(data, 0x01020304, beta), beta) == (data, 0x01020304))
        block = bytearray(data[:0x40])
        put32(block, 0x38, 77)
        check('index cipher', dec_index(enc_index(bytes(block), 77, beta), 77, beta) == bytes(block))
        body = data[:0x4F8]
        plain, seed, crc = dec_slot(enc_slot(body, 77, 3, 1234, 0x4C0, beta), 77, 3, beta)
        check('slot cipher', (plain, seed, crc) == (body, 1234, zlib.crc32(body[:0x4C0])))
    # the draws: a word that rounds up to 2^32; a product the EE's multiplier takes below the integer it sits on
    check('draw rounding', [draw(M, 3, r) for r in DRAWS] == [3, 2, 2])
    check('draw multiply', [draw(0x80000000, 514, r) for r in DRAWS] == [256, 256, 257])
    for i in range(3):   # a block written for Z-tune reads the same under every rule
        key = 0x1234ABCD + i
        body = bytes((n * 7 + i) & 0xFF for n in range(0x4F8))
        slot = enc_slot_for_all(body, key, i, 99, 0x4C0)
        check('slot for every rule', len({shuffle(slot, key + i, True, r) for r in DRAWS}) == 1
              and dec_slot(slot, key, i, False)[0] == body)
        block = bytearray(body[:0x40])
        put32(block, 0x38, key)
        put32(block, 0x3C, 6)
        head = enc_index_for_all(bytes(block), key)
        seed = lcg(key, 2, False)[1]
        check('index for every rule', len({shuffle(head, seed, True, r) for r in DRAWS}) == 1
              and dec_index(head, key, False)[:0x3C] == bytes(block[:0x3C]))
    # a key for which no block reads the same everywhere: the search gives up, and Z-tune reads what was written
    head = bytearray(0x40)
    put32(head, 0x38, 0xDE05)
    put32(head, 0x3C, 6)
    check('index, no seed reads alike', dec_index(enc_index_for_all(bytes(head), 0xDE05), 0xDE05, False)[:0x3C] == bytes(head[:0x3C]))
    for i in range(4):
        body = bytes(0x4F8)
        check('slot, no seed reads alike', dec_slot(enc_slot_for_all(body, 0xDE05, i, 99, 0x4C0), 0xDE05, i, False)[0] == body)
    # the map reads the same whichever way its lines end
    with tempfile.TemporaryDirectory() as tmp:
        other = os.path.join(tmp, 'map.tsv')
        with open(MAP, 'rb') as f:
            text = f.read().replace(b'\r\n', b'\n')
        for ends in (b'\n', b'\r\n'):
            with open(other, 'wb') as f:
                f.write(text.replace(b'\n', ends))
            check('the map with these line ends', vars(IdMap(other)) == vars(ids))
    names = set(ids.car_names.values())
    check('a name for every car', len(ids.car_names) == 744 + 12 and all(n and '_' not in n and '`' not in n for n in names))
    check('the names Z-tune shows', {"AMG Mercedes CLK-GTR Race Car '98", "Peugeot 106 Rallye '03",
                                     "Vauxhall Calibra Touring Car '94", "Mazda6 5-door '03"} <= names)
    check('a test race has no title', 'jp_mazda_testnew1_0001' not in ids.titles)
    check('icon title', len(ICON_TITLE) == 68 and ICON_TITLE.startswith(bytes.fromhex('82668271')))
    check('empty rows', len(empty_row()) == 0x238 and len(EMPTY_LICENCE) == 0x1F8)

    with tempfile.TemporaryDirectory() as tmp:
        src, out = os.path.join(tmp, 'specii'), os.path.join(tmp, 'ztune')
        made_up_save(src, ids)
        before = {n: open(os.path.join(src, SPECII.name, n), 'rb').read() for n in os.listdir(os.path.join(src, SPECII.name))}
        files, report, totals = convert_save(load_save(src, SPECII), ids)
        sources = (src, os.path.join(src, SPECII.name))
        for there in (src, os.path.join(src, 'new'), os.path.join(src, SPECII.name), os.path.join(src, SPECII.name, 'new')):
            for given in (sources, (sources[1], sources[1])):
                if given[0] != src and there == os.path.join(src, 'new'):
                    continue      # (only the save was given: the rest of its folder is not known to be a card)
                try:
                    write_card(files, there, given)
                    check('nothing written into the source', False)
                except SaveError:
                    pass
        check('nothing was written', sorted(os.listdir(src)) == [SPECII.name])
        write_card(files, out, sources)
        check('input untouched', all(open(os.path.join(src, SPECII.name, n), 'rb').read() == b for n, b in before.items()))
        check('same output twice', convert_save(load_save(src, SPECII), ids)[0] == files)
        try:
            write_card(files, out)
            check('no overwrite', False)
        except SaveError:
            pass
        for folder in (src, out):
            d = read_save(folder, names=True)
            check('every byte read (%s)' % d['game'], d['unread'] == [])
            json.dumps(pretty(d))
        result = compare_saves(src, out, ids)
        for w in result.wrong:
            fails.append('compare: ' + w)
        codes = {r['code'] for r in report}
        for code in ('car-restocked', 'wheel-removed', 'wheel-needs-disc', 'part-needs-disc', 'rivals-needs-disc',
                     'game-zone', 'part-replaced', 'setting-dropped', 'events-needs-disc', 'events-lost', 'lap-record-moved',
                     'used-cars', 'options-dropped', 'counter-repaired', 'championship-laps', 'diary', 'favourite-course-dropped',
                     'language', 'completion', 'aspec', 'arcade-open'):
            check('report has ' + code, code in codes)
        for row in report:
            check('a plain line: ' + row['code'], row['kind'] in ('do', 'lost', 'changed') and row['text'].endswith('.')
                  and not any('_' in item for item in row['items']))
        check('something only Z-tune has', totals['uses_ztune'])
        # the save's folder alone: the card is not read; the card's: what stays on it, and nothing about folders
        check('only the save given', 'card-not-read' in {r['code'] for r in convert_save(load_save(sources[1], SPECII), ids)[1]}
              and 'card-not-read' not in codes and 'stays-behind' not in codes)
        there = [os.path.join(src, 'BASCUS-97436' + n)
                 for n in ('R0000001', 'R0000002', 'B0000001', 'LSTRPLAY', 'P0000001', 'd0000003', 'EXTRA')]
        for n in there:
            os.mkdir(n)
        rows = {r['code']: r for r in convert_save(load_save(src, SPECII), ids)[1]}
        check('what stays behind', (rows['stays-behind']['count'], rows['stays-behind']['items'])
              == (4, ['Ghosts', 'Replay play list', 'Replays']))
        check('another save of the game\'s', rows.get('other-saves', {}).get('count') == 1)
        for n in there:
            os.rmdir(n)
        # with the disc: nothing to set up, the part itself, Spec II's own events and missions counted
        with_disc = convert_save(load_save(src, SPECII), ids, image=True)
        check('with the disc: nothing to do about it', not any(r['code'].endswith('-needs-disc') for r in with_disc[1]))
        check('with the disc: A-spec', with_disc[2]['aspec_ztune'] == 25 and 'aspec' not in {r['code'] for r in with_disc[1]})
        disc = dec_main(with_disc[0]['%s/%s' % (ZTUNE.name, ZTUNE.name)], False)[0]
        kit = next(v for k, v in ids.part.items() if v in ids.partneed and k >> 32 == 14)
        check('with the disc: the kit itself', u64(disc, ZTUNE.current + 0x88) == kit)
        # a course's ten best of twenty; a car bought by one of GT4's own opponent rows
        save = load_save(src, SPECII)
        p = bytearray(save.payload)
        row = bytearray(p[SPECII.courses + 2 * 0x238:SPECII.courses + 3 * 0x238])
        for n, (course, times) in enumerate(((99, range(60000, 60010)), (179, range(59995, 60015, 2)))):
            put64(row, 0, T_COURSE << 32 | course)
            for j, t in enumerate(times):
                put32(row, 8 + j * 0x30, t)
                put64(row, 16 + j * 0x30, T_CAR << 32 | 915)
            p[SPECII.courses + (1 + n) * 0x238:SPECII.courses + (2 + n) * 0x238] = row
        enemy, bought = sorted(ids.diarycar.items())[0]
        put64(p, SPECII.diary + 4 + 8, T_ENEMY << 32 | enemy)
        put64(p, SPECII.courses + 0x238 + 16, T_ENEMY << 32 | enemy)    # and a time under such a row
        # a car key past 24 bits whose low bits are the Altezza's: its paint number is nobody's to change
        paint = next(k for k in ids.colour if k >> 8 == 429) & 0xFF
        put64(p, SPECII.records + 32 * 3, T_CAR << 32 | 0xC3000000 | 429)
        put64(p, SPECII.records + 32 * 3 + 8, 1 | paint << 2)
        save.payload = bytes(p)
        merged = convert_save(save, ids)
        data = dec_main(merged[0]['%s/%s' % (ZTUNE.name, ZTUNE.name)], False)[0]
        best = [u32(data, ZTUNE.courses + i * 0x238 + 8 + j * 0x30) for i in range(128) for j in range(10)
                if u64(data, ZTUNE.courses + i * 0x238) == T_COURSE << 32 | 99]
        check('the ten best of twenty', best == [59995, 59997, 59999, 60000, 60001, 60001, 60002, 60003, 60003, 60004])
        dropped = next(r for r in merged[1] if r['code'] == 'lap-record-dropped')
        check('the ten that fell off are told', dropped['count'] == 10 and dropped['items'] == [ids.course_names[99]])
        check('diary: a car bought, by its own row', u64(data, ZTUNE.diary + 4 + 8) == bought)
        check('rankings: the car, not the opponent\'s row', bought in {u64(data, ZTUNE.courses + i * 0x238 + 8 + j * 0x30 + 8)
                                                                      for i in range(128) for j in range(10)})
        check('a damaged id keeps its paint number', u64(data, ZTUNE.records + 32 * 3 + 8) >> 2 & 0x7F == paint)
        d = read_save(out)
        r = d['garage']['records']
        check('slot bit cleared for a car with no slot', r[1]['has_slot'] == 1 and r[2]['has_slot'] == 0 and r[0]['has_slot'] == 1)
        check('oil mark', r[1]['bits_10_31'] >> 14 == 0xA6 and r[1]['bits_10_31'] & 0x7F == 25)
        check('money', d['index']['money'] == 1510000 and totals['credits'] == 1510000)
        check('paint remapped', r[0]['paint'] == 4 and d['diary']['entries'][0]['b1'] == 4)
        check('manual gearbox kept', d['options']['automatic_gear'] == 0)
        o = d['options']
        check('options GT4 cannot start with', (o['special_arcade_tuner'], o['game_zone'], o['language']) == (0, 2, 1))
        check('Valencia favourite dropped', T_COURSE << 32 | 177 not in d['favourite_courses']['ids'])
        check('championship keeps its menu stack', d['menu']['stack'] == read_save(src)['menu']['stack'] and d['menu']['stack_length'] > 0)
        check('championship', d['series']['suspended'] == 1 and 'zzs2' in d['series']['race'])
        check('counter', d['garage']['tail']['counter'] == 8)
        timed = {r['course'] & M for r in d['courses']['rows'] if any(e['value'] != NO_TIME for e in r['entries'])}
        check('time trial records moved', timed == {99})
        check('familiarity kept', any(r['course'] & M == 99 and r['bspec'][2] == 5 for r in d['courses']['rows']))
        check('prize bits', 164 in d['presents']['bits'] and 180 in d['presents']['bits'] and 34 not in d['presents']['bits'])
        check('mod event file', read_mod_ini(out) == ({ids.modrace[next(iter(ids.modrace))]: 0x00050002,
                                                       ids.racelost[next(iter(ids.racelost))]: 0x00070002, 'usl0m0035': 0x000B0002}, True))
        # (A-spec: a retail race 9, a Spec II event's 5, mission 35 11; Z-tune counts only the first)
        check('summary counts what GT Mode counts',
              (totals['aspec_specii'], totals['aspec_ztune'], totals['races_won'], totals['days']) == (25, 9, 7, 6))

        save = load_save(src, SPECII)
        p = bytearray(save.payload)
        put64(p, SPECII.records, T_CAR << 32 | min(ids.carneed))   # driving an imported car
        put64(p, SPECII.records + 32 * 3, T_CAR << 32 | 999999)    # a car Spec II 1.10 has not
        put32(p, SPECII.series + 0x20, 0)                          # no championship: the menus start fresh
        save.payload = bytes(p)
        other = convert_save(save, ids)
        codes = {r['code'] for r in other[1]}
        data = dec_main(other[0]['%s/%s' % (ZTUNE.name, ZTUNE.name)], False)[0]
        fresh = lambda d: d[ZTUNE.menu:ZTUNE.menu + 0x40] == bytes(0x40) and u32(d, ZTUNE.menu + 0x40) == M
        check('menus start fresh with no championship', fresh(data))
        put32(p, SPECII.series + 0x20, 1)                          # a championship, but no menu stack saved
        put32(p, SPECII.menu + 0x40, M)
        save.payload = bytes(p)
        data = dec_main(convert_save(save, ids)[0]['%s/%s' % (ZTUNE.name, ZTUNE.name)], False)[0]
        check('menus start fresh with no stack saved', fresh(data))
        check('driving an imported car', 'driving-needs-disc' in codes and 'driving-needs-disc' not in {r['code'] for r in report})
        check('unknown car', 'unknown-car' in codes and 'unknown-car' not in {r['code'] for r in report})

        x = d['garage']['current_car']
        check('wheels', x['wheels'][0] == T_WHEEL << 32 | min(ids.wheelonly) and x['wheels'][1] == NONE)
        check('note of a prize row left out', x['sheets'][0]['enemy'] == NONE)
        check('rival kept', [v['car'] >> 32 for v in d['series']['drivers']] == [T_CAR, T_ENEMY, T_CAR, T_CAR, T_CAR, T_CAR])

        # ids whose table is none of the game's, everywhere one is copied
        save = load_save(src, SPECII)
        p, bad = bytearray(save.payload), 0x63 << 32 | 5
        for o in (SPECII.records, SPECII.current, SPECII.current + 8, SPECII.current + 0x10, SPECII.current + 0x4B0, SPECII.courses + 0x238,
                  SPECII.courses + 0x10, SPECII.machine, SPECII.machine + 0x10, SPECII.available, SPECII.available + 0x2000,
                  SPECII.fav_cars + 8, SPECII.fav_courses + 8, SPECII.series + 0x38):
            put64(p, o, bad)
        save.payload = bytes(p)
        rows = convert_save(save, ids)
        check('bad ids reported', 'bad-id' in {r['code'] for r in rows[1]})
        other = os.path.join(tmp, 'bad')
        write_card(rows[0], other)
        data = dec_main(open(os.path.join(other, ZTUNE.name, ZTUNE.name), 'rb').read(), False)[0]
        check('no bad id copied', struct.pack('<Q', bad) not in data)
        c = Converter(ids)
        half, whole = bytearray(SPECII.payload), bytearray(ZTUNE.payload)
        struct.pack_into('<32sB', half, SPECII.series, b'ex_dream_0800', 1)   # two races longer in Z-tune
        c.series(half, whole)
        check('longer championship dropped', not any(whole) and c.report.list()[0]['code'] == 'championship-cleared')
        # odd input ends in the converter's own error
        path = os.path.join(src, SPECII.name, SPECII.name)
        data = bytearray(before[SPECII.name])
        data[1000] ^= 1
        for bad in (bytes(data), bytes(data[:100])):
            with open(path, 'wb') as f:
                f.write(bad)
            try:
                load_save(src, SPECII)
                check('damaged file refused', False)
            except SaveError:
                pass
    for f in fails:
        print('FAIL', f)
    print('selftest: %s' % ('%d failures' % len(fails) if fails else 'all passed'))
    return 1 if fails else 0


# ================================================================ command line

def print_report(report):
    for row in report:
        print('  [%s %s x%d] %s' % (row['code'], row['kind'], row['count'], row['text']))
        for item in row['items']:
            print('      %s' % item)


def main(argv):
    p = argparse.ArgumentParser(description='A Spec II save as a Z-tune save.')
    p.add_argument('--map', default=MAP, help='specii_save_map.tsv')
    sub = p.add_subparsers(dest='command', required=True)
    c = sub.add_parser('convert')
    c.add_argument('specii_save_dir')
    c.add_argument('out_card_dir')
    c.add_argument('--specii-image', action='store_true', help="Spec II's disc is set up in Z-tune")
    c = sub.add_parser('dump')
    c.add_argument('save_dir')
    c.add_argument('--names', action='store_true', help='show the profile name and other names')
    c = sub.add_parser('compare')
    c.add_argument('specii_save_dir')
    c.add_argument('ztune_save_dir')
    c.add_argument('--specii-image', action='store_true', help='the save was converted with it')
    sub.add_parser('selftest')
    a = p.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):   # (a damaged save's strings must not stop the printing)
        if hasattr(stream, 'reconfigure'):
            stream.reconfigure(encoding='utf-8', errors='replace')
    try:
        if a.command == 'dump':
            print(json.dumps(pretty(read_save(a.save_dir, a.names)), indent=1))
            return 0
        ids = IdMap(a.map)
        if a.command == 'selftest':
            return selftest(ids)
        if a.command == 'convert':
            save = load_save(a.specii_save_dir, SPECII)
            files, report, totals = convert_save(save, ids, a.specii_image)
            write_card(files, a.out_card_dir, (a.specii_save_dir, save.folder))
            for k, v in totals.items():
                print('%-16s %s' % (k, '-' if v is None else v))
            print_report(report)
            print('written:', ', '.join(files))
            return 0
        result = compare_saves(a.specii_save_dir, a.ztune_save_dir, ids, a.specii_image)
        for title, rows in (('changed by rule', result.changed), ('not carried', result.left)):
            print(title + ':')
            for what, n in rows.items():
                if n:
                    print('  %4d x %s' % (n, what))
        for w in result.wrong[:200]:
            print('MISMATCH', w)
        print('%d fields checked, %d mismatches' % (result.checked, len(result.wrong)))
        return 1 if result.wrong else 0
    except SaveError as e:
        print('error:', e, file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
