"""Compare IOP modules (IRX files and IOPRP/DNAS IMG ROMDIR contents) across retail, beta and Spec II discs.
usage: py -3 -I tools/lowlevel_irx.py   (reads the three ISOs listed below, writes md tables to stdout)
Nothing is extracted to disk except into memory."""
import sys, struct, hashlib, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso_ls
ISOS = {'retail': 'D:/GT4/SCUS-97328 (1.01).iso', 'beta': 'C:/Users/scott/Downloads/GranTurismo4.iso',
        'specii': 'D:/GT4_specii/GT4_SpecII_1.10.iso'}
def files(path, pred):
    f, out = iso_ls.listing(path); d = {}
    for lba, size, name in out:
        if pred(name):
            f.seek(lba * 2048); d[name] = f.read(size)
    return d
def romdir(img):
    """IOPRP ROMDIR: 16-byte entries name[10] extinfo:u16 size:u32; starts with 'RESET'."""
    i = img.find(b'RESET\0'); ents = []; off = 0
    base = i
    while True:
        n, ext, sz = struct.unpack_from('<10sHI', img, i); n = n.rstrip(b'\0').decode('latin1')
        if not n: break
        ents.append((n, sz)); i += 16
    # data follows the directory; each file padded to 16
    # find where data starts: after ROMDIR dir + EXTINFO file (names sorted: RESET, ROMDIR, EXTINFO first)
    sizes = dict(ents)
    pos = base
    # RESET data begins at file offset 0 of the image (RESET is at the head)
    out = {}; p = 0
    for n, sz in ents:
        out[n] = img[p:p + sz]; p += (sz + 15) & ~15
    return out
md = {k: files(v, lambda n: n.upper().startswith('/IRX/') or n.upper().endswith(('.IMG', '.ERX'))) for k, v in ISOS.items()}
names = sorted(set(n for d in md.values() for n in d))
print('| file | retail size | beta size | specii size | beta==specii | retail==beta |')
print('|---|---|---|---|---|---|')
for n in names:
    r, b, s = (md[k].get(n) for k in ('retail', 'beta', 'specii'))
    f = lambda x: '-' if x is None else '%d' % len(x)
    h = lambda x: None if x is None else hashlib.md5(x).hexdigest()
    print('| %s | %s | %s | %s | %s | %s |' % (n, f(r), f(b), f(s), 'same' if h(b) == h(s) and b else ('-' if b is None and s is None else 'DIFF'),
          'same' if r and b and h(r) == h(b) else ('-' if not (r and b) else 'DIFF')))
print()
rimg = md['retail']['/IOPRP300.IMG']; bimg = md['beta']['/DNAS310.IMG']; simg = md['specii']['/DNAS310.IMG']
print('DNAS310.IMG beta==specii:', bimg == simg)
R = romdir(rimg); B = romdir(bimg)
print('| ROMDIR module | retail IMG | beta IMG | note |'); print('|---|---|---|---|')
for n in sorted(set(R) | set(B), key=lambda x: (x not in R, x)):
    r, b = R.get(n), B.get(n)
    note = ''
    if r and b: note = 'same' if r == b else 'DIFF'
    elif b: note = 'beta only'
    else: note = 'retail only'
    print('| %s | %s | %s | %s |' % (n, len(r) if r else '-', len(b) if b else '-', note))
# do IMG-embedded modules equal disc IRX files?
alln = {}
for k in ('retail', 'beta'):
    for n, d in md[k].items():
        alln.setdefault(hashlib.md5(d).hexdigest(), []).append((k, n))
print()
for tag, R_ in (('retail', R), ('beta', B)):
    for n, d in R_.items():
        h = hashlib.md5(d).hexdigest()
        if len(d) > 1000 and h in alln: print('IMG module', tag, n, 'equals disc file', alln[h])
