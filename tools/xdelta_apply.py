"""Apply an xdelta3 (VCDIFF, optional DJW secondary compression) patch.

usage: py -3 -I tools/xdelta_apply.py <source.iso> <patch.xdelta | patch.zip> <out.iso>

A .zip is read in place: its first .xdelta entry is streamed without extracting it.
Every window's Adler-32 is checked. The output is written window by window.
"""
import sys, os, zipfile, zlib, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

src_path, patch_path, out_path = sys.argv[1:4]

if patch_path.lower().endswith('.zip'):
    z = zipfile.ZipFile(patch_path)
    name = next(n for n in z.namelist() if n.lower().endswith('.xdelta'))
    f = z.open(name)
else:
    f = open(patch_path, 'rb')

def rd(n):
    b = f.read(n)
    if len(b) < n: raise EOFError
    return b

def vi():
    v = 0
    while True:
        b = rd(1)[0]; v = (v << 7) | (b & 0x7f)
        if not b & 0x80: return v

def vib(b, p):
    v = 0
    while True:
        c = b[p]; p += 1; v = (v << 7) | (c & 0x7f)
        if not c & 0x80: return v, p

# ---- DJW secondary decoder (xdelta3 djw.h)
class Bits:
    def __init__(s, b, p): s.b = b; s.p = p; s.mask = 0x100; s.cur = 0
    def bits(s, n):
        v = 0; vm = 1 << n
        if s.mask == 0x100: s._nb()
        while True:
            vm >>= 1
            if s.cur & s.mask: v |= vm
            s.mask <<= 1
            if vm == 1: return v
            if s.mask == 0x100: s._nb()
    def _nb(s):
        s.cur = s.b[s.p]; s.p += 1; s.mask = 1

def build(clen, abs_max):
    asize = len(clen)
    nr = [0] * (abs_max + 2)
    for c in clen: nr[c] += 1
    mn = next((i for i in range(1, abs_max + 1) if nr[i]), abs_max + 1)
    mx = next((i for i in range(abs_max, 0, -1) if nr[i]), 0)
    base = [0] * (abs_max + 2); limit = [0] * (abs_max + 2); tb = [0] * (abs_max + 2)
    limit[mn] = nr[mn] - 1
    for i in range(mn + 1, mx + 1):
        ll = (limit[i - 1] + 1) << 1
        tb[i] = tb[i - 1] + nr[i - 1]; limit[i] = ll + nr[i] - 1; base[i] = ll - tb[i]
    inorder = [0] * asize
    for i, l in enumerate(clen):
        if l: inorder[tb[l]] = i; tb[l] += 1
    return inorder, base, limit, mn, mx

def dsym(B, tab, maxsym):
    inorder, base, limit, mn, mx = tab
    code = 0; bits = 0
    while True:
        if bits == mx: raise ValueError('corrupt')
        if B.mask == 0x100: B._nb()
        bits += 1; code <<= 1
        if B.cur & B.mask: code |= 1
        B.mask <<= 1
        if bits >= mn and code <= limit[bits]: break
    off = code - base[bits]
    if base[bits] <= code and off <= maxsym: return inorder[off]
    raise ValueError('corrupt2')

def updmtf(m, i):
    s = m[i]
    for k in range(i, 0, -1): m[k] = m[k - 1]
    m[0] = s; return s

def dec12(B, tab, mtf, elts, skip):
    vals = [0] * elts; n = 0; rep = 0; mt = 0; s = 0
    while n < elts:
        if skip and n >= skip and vals[n - skip] == 0: vals[n] = 0; n += 1; continue
        if rep: vals[n] = mtf[0]; n += 1; rep -= 1; continue
        if mt: vals[n] = updmtf(mtf, mt); n += 1; mt = 0; continue
        mt = dsym(B, tab, 22)
        if mt <= 1: rep = (mt + 1) << s; mt = 0; s += 1
        else: mt -= 1; s = 0
    return vals

E12 = [9, 10, 3, 11, 2, 12, 13, 1, 14, 15, 16, 17, 18, 19, 20]; B12 = [4, 5, 6, 7, 8]

def djw_decode(buf):
    dsz, p = vib(buf, 0)
    B = Bits(buf, p)
    groups = B.bits(3) + 1
    ss = (B.bits(5) + 1) * 5 if groups > 1 else dsz
    sectors = 1 + (dsz - 1) // ss
    nc = B.bits(4) + 7
    cl = [B.bits(4) for _ in range(nc)] + [0] * (22 - nc)
    cltab = build(cl, 15)
    mtf = [0] + B12 + E12
    clen = dec12(B, cltab, mtf, 256 * groups, 256)
    tabs = [build(clen[g * 256:(g + 1) * 256], 20) for g in range(groups)]
    selg = None
    if groups > 1:
        sc = [B.bits(3) for _ in range(groups + 1)]
        sm = list(range(groups + 1))
        selg = dec12(B, build(sc, 7), sm, sectors, 0)
    out = bytearray()
    for c in range(sectors):
        t = tabs[selg[c]] if groups > 1 else tabs[0]
        n = min(ss, dsz - len(out))
        for _ in range(n): out.append(dsym(B, t, 256))
    assert len(out) == dsz
    return bytes(out)

# ---- RFC 3284 default code table
def mk():
    T = [None] * 256
    T[0] = (('R', 0, 0),)
    T[1] = (('A', 0, 0),)
    for s in range(1, 18): T[1 + s] = (('A', s, 0),)
    i = 19
    for m in range(9):
        T[i] = (('C', 0, m),); i += 1
        for s in range(4, 19): T[i] = (('C', s, m),); i += 1
    for m in range(9):
        for a in range(1, 5):
            for c in range(4, (7 if m < 6 else 5)): T[i] = (('A', a, 0), ('C', c, m)); i += 1
    for m in range(9): T[i] = (('C', 4, m), ('A', 1, 0)); i += 1
    assert i == 256
    return T
TAB = mk()

hdr = rd(4)
assert hdr[:3] == b'\xd6\xc3\xc4', 'not a VCDIFF file'
hi = rd(1)[0]
if hi & 1: rd(1)                       # secondary compressor id
assert not hi & 2, 'custom code tables are not supported'
if hi & 4: n = vi(); print('app header:', rd(n).decode('latin-1'))

src = open(src_path, 'rb')
out = open(out_path, 'wb')
tpos = 0; wno = 0; t0 = time.time()
while True:
    try: wi = rd(1)[0]
    except EOFError: break
    sl = sp = 0
    if wi & 3:
        assert wi & 1, 'VCD_TARGET source windows are not supported'
        sl = vi(); sp = vi()
    vi()                               # delta encoding length
    tl = vi(); di = rd(1)[0]; dlen = vi(); ilen = vi(); alen = vi()
    cks = int.from_bytes(rd(4), 'big') if wi & 4 else None
    D = rd(dlen); I = rd(ilen); A = rd(alen)
    if di & 1: D = djw_decode(D)
    if di & 2: I = djw_decode(I)
    if di & 4: A = djw_decode(A)
    S = b''
    if sl:
        src.seek(sp); S = src.read(sl); assert len(S) == sl, 'source too short'
    W = bytearray()
    near = [0] * 4; same = [0] * 768; nn = 0
    dp = ip = ap = 0
    while ip < len(I):
        c = I[ip]; ip += 1
        for k, s, m in TAB[c]:
            if s == 0: s, ip = vib(I, ip)
            if k == 'A':
                W += D[dp:dp + s]; dp += s
            elif k == 'R':
                W += bytes((D[dp],)) * s; dp += 1
            else:
                here = sl + len(W)
                if m == 0: a, ap = vib(A, ap)
                elif m == 1: v, ap = vib(A, ap); a = here - v
                elif m < 6: v, ap = vib(A, ap); a = near[m - 2] + v
                else: b = A[ap]; ap += 1; a = same[(m - 6) * 256 + b]
                near[nn] = a; nn = (nn + 1) & 3; same[a % 768] = a
                rem = s
                while rem:
                    if a < sl:
                        n2 = min(rem, sl - a); W += S[a:a + n2]
                    else:
                        o = a - sl; n2 = rem
                        if o + n2 <= len(W): W += W[o:o + n2]
                        else:                       # overlapping copy: byte by byte
                            for q in range(n2): W.append(W[o + q])
                    a += n2; rem -= n2
    assert len(W) == tl, (wno, len(W), tl)
    if cks is not None:
        assert zlib.adler32(bytes(W)) == cks, 'Adler-32 mismatch in window %d' % wno
    out.write(W); tpos += tl; wno += 1
    if wno % 20 == 0:
        print('window %d  %.2f GB  %.0f s' % (wno, tpos / 2**30, time.time() - t0), flush=True)
out.close()
print('done: %d windows, %d bytes' % (wno, tpos))
