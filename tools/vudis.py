#!/usr/bin/env python3
"""PS2 VU micro-mode disassembler.

Usage: py -3 tools/vudis.py <micro.bin> <start> [start ...] [--base N] [--nofollow]

<micro.bin> is a micro-memory image (byte address = file offset, unless --base shifts it).
Each <start> (byte address) is disassembled until the instruction after the first E-bit;
branch/BAL targets outside the ranges already printed are then disassembled too (until an
unconditional B/JR/JALR plus its delay slot, or E-bit + 1), unless --nofollow is given.
Instructions are 64 bits: lower word at +0, upper word at +4. Branch offsets are in
instructions relative to the delay slot (target = pc + 8 + imm*8).
"""
import struct
import sys

DEST = lambda w: ''.join(c for c, b in zip('xyzw', (24, 23, 22, 21)) if w >> b & 1)
BC = 'xyzw'


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


# ---------------------------------------------------------------- upper (FMAC) ----
def upper(w):
    d = DEST(w)
    ft, fs, fd = w >> 16 & 31, w >> 11 & 31, w >> 6 & 31
    op = w & 63
    dd = '.' + d if d else ''
    FT, FS, FD = 'vf%02d' % ft, 'vf%02d' % fs, 'vf%02d' % fd
    if op < 0x1C:
        name = ['add', 'sub', 'madd', 'msub', 'max', 'mini', 'mul'][op >> 2] + BC[op & 3]
        return '%s%s %s, %s, %s%s' % (name, dd, FD, FS, FT, BC[op & 3])
    simple3 = {0x28: 'add', 0x29: 'madd', 0x2A: 'mul', 0x2B: 'max', 0x2C: 'sub', 0x2D: 'msub',
               0x2E: 'opmsub', 0x2F: 'mini'}
    if op in simple3:
        return '%s%s %s, %s, %s' % (simple3[op], dd, FD, FS, FT)
    qi = {0x1C: ('mulq', 'Q'), 0x1D: ('maxi', 'I'), 0x1E: ('muli', 'I'), 0x1F: ('minii', 'I'),
          0x20: ('addq', 'Q'), 0x21: ('maddq', 'Q'), 0x22: ('addi', 'I'), 0x23: ('maddi', 'I'),
          0x24: ('subq', 'Q'), 0x25: ('msubq', 'Q'), 0x26: ('subi', 'I'), 0x27: ('msubi', 'I')}
    if op in qi:
        n, r = qi[op]
        return '%s%s %s, %s, %s' % (n, dd, FD, FS, r)
    if op >= 0x3C:
        x = (fd << 2) | (op & 3)
        if x < 0x10:
            name = ['adda', 'suba', 'madda', 'msuba'][x >> 2] + BC[x & 3]
            return '%s%s ACC, %s, %s%s' % (name, dd, FS, FT, BC[x & 3])
        if 0x18 <= x < 0x1C:
            return 'mula%s%s ACC, %s, %s%s' % (BC[x & 3], dd, FS, FT, BC[x & 3])
        if 0x10 <= x < 0x18:
            name = ('itof', 'ftoi')[(x >> 2) & 1] + ('0', '4', '12', '15')[x & 3]
            return '%s%s %s, %s' % (name, dd, FT, FS)
        if x == 0x1D:
            return 'abs%s %s, %s' % (dd, FT, FS)
        if x == 0x1F:
            return 'clipw.xyz %s, %sw' % (FS, FT)
        aq = {0x1C: ('mulaq', 'Q'), 0x1E: ('mulai', 'I'), 0x20: ('addaq', 'Q'), 0x21: ('maddaq', 'Q'),
              0x22: ('addai', 'I'), 0x23: ('maddai', 'I'), 0x24: ('subaq', 'Q'), 0x25: ('msubaq', 'Q'),
              0x26: ('subai', 'I'), 0x27: ('msubai', 'I')}
        if x in aq:
            n, r = aq[x]
            return '%s%s ACC, %s, %s' % (n, dd, FS, r)
        a3 = {0x28: 'adda', 0x29: 'madda', 0x2A: 'mula', 0x2C: 'suba', 0x2D: 'msuba', 0x2E: 'opmula'}
        if x in a3:
            return '%s%s ACC, %s, %s' % (a3[x], dd, FS, FT)
        if x == 0x2F:
            return 'nop'
    return '.upper 0x%08x' % w


# ---------------------------------------------------------------- lower ----
# returns (text, branch_target_or_None, kind) where kind in None/'cond'/'uncond'/'call'/'jump'
def lower(w, pc):
    d = DEST(w)
    dd = '.' + d if d else ''
    it, is_, id_ = w >> 16 & 31, w >> 11 & 31, w >> 6 & 31
    IT, IS, ID = 'vi%02d' % it, 'vi%02d' % is_, 'vi%02d' % id_
    FT, FS = 'vf%02d' % it, 'vf%02d' % is_
    imm11 = sx(w & 0x7FF, 11)
    imm15 = ((w >> 10) & 0x7800) | (w & 0x7FF)
    imm12 = ((w >> 10) & 0x800) | (w & 0x7FF)
    imm24 = w & 0xFFFFFF
    fsf, ftf = BC[w >> 21 & 3], BC[w >> 23 & 3]
    tgt = (pc + 8 + imm11 * 8) & 0x3FFF
    op = w >> 25
    if op == 0x00: return 'lq%s %s, %d(%s)' % (dd, FT, imm11, IS), None, None
    if op == 0x01: return 'sq%s %s, %d(%s)' % (dd, FS, imm11, IT), None, None
    if op == 0x04: return 'ilw%s %s, %d(%s)' % (dd, IT, imm11, IS), None, None
    if op == 0x05: return 'isw%s %s, %d(%s)' % (dd, IT, imm11, IS), None, None
    if op == 0x08: return 'iaddiu %s, %s, 0x%x' % (IT, IS, imm15), None, None
    if op == 0x09: return 'isubiu %s, %s, 0x%x' % (IT, IS, imm15), None, None
    if op == 0x10: return 'fceq vi01, 0x%06x' % imm24, None, None
    if op == 0x11: return 'fcset 0x%06x' % imm24, None, None
    if op == 0x12: return 'fcand vi01, 0x%06x' % imm24, None, None
    if op == 0x13: return 'fcor vi01, 0x%06x' % imm24, None, None
    if op == 0x14: return 'fseq %s, 0x%03x' % (IT, imm12), None, None
    if op == 0x15: return 'fsset 0x%03x' % imm12, None, None
    if op == 0x16: return 'fsand %s, 0x%03x' % (IT, imm12), None, None
    if op == 0x17: return 'fsor %s, 0x%03x' % (IT, imm12), None, None
    if op == 0x18: return 'fmeq %s, %s' % (IT, IS), None, None
    if op == 0x1A: return 'fmand %s, %s' % (IT, IS), None, None
    if op == 0x1B: return 'fmor %s, %s' % (IT, IS), None, None
    if op == 0x1C: return 'fcget %s' % IT, None, None
    if op == 0x20: return 'b L%04X' % tgt, tgt, 'uncond'
    if op == 0x21: return 'bal %s, L%04X' % (IT, tgt), tgt, 'call'
    if op == 0x24: return 'jr %s' % IS, None, 'jump'
    if op == 0x25: return 'jalr %s, %s' % (IT, IS), None, 'calljr'
    br2 = {0x28: 'ibeq', 0x29: 'ibne'}
    if op in br2: return '%s %s, %s, L%04X' % (br2[op], IT, IS, tgt), tgt, 'cond'
    br1 = {0x2C: 'ibltz', 0x2D: 'ibgtz', 0x2E: 'iblez', 0x2F: 'ibgez'}
    if op in br1: return '%s %s, L%04X' % (br1[op], IS, tgt), tgt, 'cond'
    if op == 0x40:
        f = w & 63
        if f == 0x30: return 'iadd %s, %s, %s' % (ID, IS, IT), None, None
        if f == 0x31: return 'isub %s, %s, %s' % (ID, IS, IT), None, None
        if f == 0x32: return 'iaddi %s, %s, %d' % (IT, IS, sx(id_, 5)), None, None
        if f == 0x34: return 'iand %s, %s, %s' % (ID, IS, IT), None, None
        if f == 0x35:
            if it == 0 and is_ == 0 and id_ == 0:
                return 'nop  (ior vi00,vi00,vi00)', None, None
            return 'ior %s, %s, %s' % (ID, IS, IT), None, None
        if f >= 0x3C:
            x = (id_ << 2) | (f & 3)
            if x == 0x30:
                if not d and it == 0 and is_ == 0: return 'nop', None, None
                return 'move%s %s, %s' % (dd, FT, FS), None, None
            t = {
                0x31: 'mr32%s %s, %s' % (dd, FT, FS),
                0x34: 'lqi%s %s, (%s++)' % (dd, FT, IS),
                0x35: 'sqi%s %s, (%s++)' % (dd, FS, IT),
                0x36: 'lqd%s %s, (--%s)' % (dd, FT, IS),
                0x37: 'sqd%s %s, (--%s)' % (dd, FS, IT),
                0x38: 'div Q, %s%s, %s%s' % (FS, fsf, FT, ftf),
                0x39: 'sqrt Q, %s%s' % (FT, ftf),
                0x3A: 'rsqrt Q, %s%s, %s%s' % (FS, fsf, FT, ftf),
                0x3B: 'waitq',
                0x3C: 'mtir %s, %s%s' % (IT, FS, fsf),
                0x3D: 'mfir%s %s, %s' % (dd, FT, IS),
                0x3E: 'ilwr%s %s, (%s)' % (dd, IT, IS),
                0x3F: 'iswr%s %s, (%s)' % (dd, IT, IS),
                0x40: 'rnext%s %s, R' % (dd, FT),
                0x41: 'rget%s %s, R' % (dd, FT),
                0x42: 'rinit R, %s%s' % (FS, fsf),
                0x43: 'rxor R, %s%s' % (FS, fsf),
                0x64: 'mfp%s %s, P' % (dd, FT),
                0x68: 'xtop %s' % IT,
                0x69: 'xitop %s' % IT,
                0x6C: 'xgkick %s' % IS,
                0x70: 'esadd P, %s' % FS, 0x71: 'ersadd P, %s' % FS,
                0x72: 'eleng P, %s' % FS, 0x73: 'erleng P, %s' % FS,
                0x74: 'eatanxy P, %s' % FS, 0x75: 'eatanxz P, %s' % FS,
                0x76: 'esum P, %s' % FS,
                0x78: 'esqrt P, %s%s' % (FS, fsf), 0x79: 'ersqrt P, %s%s' % (FS, fsf),
                0x7A: 'ercpr P, %s%s' % (FS, fsf), 0x7B: 'waitp',
                0x7C: 'esin P, %s%s' % (FS, fsf), 0x7D: 'eatan P, %s%s' % (FS, fsf),
                0x7E: 'eexp P, %s%s' % (FS, fsf),
            }.get(x)
            if t: return t, None, None
    return '.lower 0x%08x' % w, None, None


def flags(u):
    return ''.join(c for c, b in zip('IEMDT', (31, 30, 29, 28, 27)) if u >> b & 1)


def decode(img, base, pc):
    off = pc - base
    lo, up = struct.unpack_from('<II', img, off)
    ut = upper(up)
    if up >> 31 & 1:
        f = struct.unpack('<f', struct.pack('<I', lo))[0]
        lt, tgt, kind = 'loi %.9g  (0x%08x)' % (f, lo), None, None
    else:
        lt, tgt, kind = lower(lo, pc)
    return lo, up, ut, lt, tgt, kind


def walk(img, base, start, entry):
    """Yield instructions from start. entry=True: stop at E-bit + 1; else stop at
    unconditional B/JR (+delay slot) or E-bit + 1."""
    pc, stop_after = start, None
    while base <= pc < base + len(img):
        r = decode(img, base, pc)
        yield pc, r
        if stop_after is not None and pc >= stop_after:
            return
        up, kind = r[1], r[5]
        if stop_after is None and (up >> 30 & 1 or (not entry and kind in ('uncond', 'jump'))):
            stop_after = pc + 8
        pc += 8


def main(argv):
    args = [a for a in argv if not a.startswith('--')]
    base = 0
    if '--base' in argv:
        base = int(argv[argv.index('--base') + 1], 0)
        args.remove(argv[argv.index('--base') + 1])
    follow = '--nofollow' not in argv
    img = open(args[0], 'rb').read()
    starts = [int(a, 0) for a in args[1:]]
    done, out = set(), []
    queue = [(s, True) for s in starts]
    targets = set(starts)
    blocks = []
    while queue:
        s, entry = queue.pop(0)
        if s in done:
            continue
        ins = list(walk(img, base, s, entry))
        for pc, r in ins:
            done.add(pc)
            if r[4] is not None:
                targets.add(r[4])
                if follow and r[4] not in done and all(r[4] != q[0] for q in queue):
                    queue.append((r[4], False))
        blocks.append((s, entry, ins))
    for s, entry, ins in blocks:
        out.append('; ---- %s 0x%04X ----' % ('program' if entry else 'branch target', s))
        for pc, (lo, up, ut, lt, tgt, kind) in ins:
            lab = 'L%04X:' % pc if pc in targets else ''
            out.append('%-7s %04X: %08x %08x  %-5s %-34s %s' % (lab, pc, up, lo, flags(up), ut, lt))
        out.append('')
    print('\n'.join(out))


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1:])
