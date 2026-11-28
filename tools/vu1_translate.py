#!/usr/bin/env python3
"""Translate VU micro code to C++ (src/hal/vu1_gen.cpp), ahead of time, for src/hal/vu1_rt.h.

Usage: py -3 tools/vu1_translate.py [--name Vu0Exec] <micro.bin> <out.cpp> [entry ...]
Entries are byte addresses. With none, the MSCAL jump table GT4's VU1 image starts at 0x1B08
(slots of 5 instruction pairs, each starting with `bal vi15, L0000`) is scanned.

Every reachable instruction pair becomes a labelled block; control flow is gotos. A branch's
delay slot is copied inline after the branch, an E-bit pair is followed by its successor and a
return. jr goes through one dispatch switch over every label. See vu1_rt.h for the timing
model (Q, flags, branch-read of a just-written vi)."""
import re
import struct
import sys

LANES = 'xyzw'


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


def dest_of(w):
    return w >> 21 & 0xF  # bit3 = x ... bit0 = w


def lanes(dest):
    return [j for j in range(4) if dest & (8 >> j)]


class Unsupported(Exception):
    pass


# ---------------------------------------------------------------- upper ----
# returns (reads, compute, commit) C snippets
def upper(w):
    dest = dest_of(w)
    ft, fs, fd = w >> 16 & 31, w >> 11 & 31, w >> 6 & 31
    op = w & 63
    BCN = ['add', 'sub', 'madd', 'msub', 'max', 'mini', 'mul']

    def arith(base, b2, dst):
        # b2: C expression for operand 2 in lane j (uses `j`)
        exprs = {
            'add': 'a + b', 'sub': 'a - b', 'mul': 'a * b',
            'madd': 'VuIn(v.acc.f[j]) + a * b', 'msub': 'VuIn(v.acc.f[j]) - a * b',
            'max': 'std::fmax(a, b)', 'mini': 'std::fmin(a, b)',
        }
        reads = 'VuStall(v, %d); VuStall(v, %d);' % (fs, ft)
        if base in ('max', 'mini'):
            # PCSX2 fp_max/fp_min (VUops.cpp:785-798): integer compare of the raw bits, no operand
            # clamp, no MAC/status update (microVU_Upper.inl:270-272). ACC is never a destination.
            assert dst != 'acc' and b2.startswith('VuIn(') and b2.endswith(')')
            fn = 'VuFpMax' if base == 'max' else 'VuFpMin'
            inner = b2[5:-1]
            rawb = inner.replace('.f[', '.u[') if inner.startswith('v.vf[') else 'VuU(%s)' % inner
            # all four lanes at once (VuWriteRaw keeps the dest lanes): ft's register, or one value
            m4 = re.fullmatch(r'v\.vf\[(\d+)\]\.u\[j\]', rawb)
            if m4 or 'j' not in rawb:
                b4 = ('_mm_loadu_si128(reinterpret_cast<const __m128i*>(v.vf[%s].u))' % m4.group(1)) if m4 else '_mm_set1_epi32(int(%s))' % rawb
                comp = ('alignas(16) uint32_t ut[4]; _mm_store_si128(reinterpret_cast<__m128i*>(ut), %s4('
                        '_mm_loadu_si128(reinterpret_cast<const __m128i*>(v.vf[%d].u)), %s));' % (fn, fs, b4))
            else:
                comp = ('uint32_t ut[4] = {}; for (int j = 0; j < 4; j++) { if (!(%d & (8 >> j))) continue; '
                        'ut[j] = %s(v.vf[%d].u[j], %s); }' % (dest, fn, fs, rawb))
            return reads, comp, 'VuWriteRaw(v, &v.vf[%d], %d, %d, ut);' % (dst, dst, dest)
        # packed: every lane computed (VuWriteD keeps the dest lanes), each lane's IEEE ops as in
        # the scalar form, so the results are the same bits
        m = re.fullmatch(r'VuIn\(v\.vf\[(\d+)\]\.f\[(j|\d)\]\)', b2)
        if m and m.group(2) == 'j':
            b4 = 'VuIn4(v.vf[%s])' % m.group(1)
        else:
            b4 = '_mm_set1_ps(%s)' % b2
        ops = {
            'add': '_mm_add_ps(a, b)', 'sub': '_mm_sub_ps(a, b)', 'mul': '_mm_mul_ps(a, b)',
            'madd': '_mm_add_ps(VuIn4(v.acc), _mm_mul_ps(a, b))', 'msub': '_mm_sub_ps(VuIn4(v.acc), _mm_mul_ps(a, b))',
        }
        comp = '__m128 ut; { const __m128 a = VuIn4(v.vf[%d]), b = %s; ut = %s; }' % (fs, b4, ops[base])
        if dst == 'acc':
            commit = 'VuWrite(v, &v.acc, -1, %d, ut);' % dest
        else:
            commit = 'VuWrite(v, &v.vf[%d], %d, %d, ut);' % (dst, dst, dest)
        return reads, comp, commit

    bc = lambda l: 'VuIn(v.vf[%d].f[%d])' % (ft, l)
    vec = 'VuIn(v.vf[%d].f[j])' % ft
    if op < 0x1C:
        return arith(BCN[op >> 2], bc(op & 3), fd)
    simple3 = {0x28: 'add', 0x29: 'madd', 0x2A: 'mul', 0x2B: 'max', 0x2C: 'sub', 0x2D: 'msub', 0x2F: 'mini'}
    if op in simple3:
        return arith(simple3[op], vec, fd)
    if op == 0x2E:  # opmsub fd = acc - fs.yzx * ft.zxy
        return ('VuStall(v, %d); VuStall(v, %d);' % (fs, ft),
                '__m128 ut = _mm_sub_ps(VuIn4(v.acc), VuOpm(v.vf[%d], v.vf[%d]));' % (fs, ft),
                'VuWriteOpm(v, &v.vf[%d], %d, ut);' % (fd, fd))
    qi = {0x1C: ('mul', 'Q'), 0x1D: ('max', 'I'), 0x1E: ('mul', 'I'), 0x1F: ('mini', 'I'),
          0x20: ('add', 'Q'), 0x21: ('madd', 'Q'), 0x22: ('add', 'I'), 0x23: ('madd', 'I'),
          0x24: ('sub', 'Q'), 0x25: ('msub', 'Q'), 0x26: ('sub', 'I'), 0x27: ('msub', 'I')}
    if op in qi:
        n, r = qi[op]
        return arith(n, 'VuIn(v.i)', fd) if r == 'I' else _q(arith(n, 'qv', fd))
    if op >= 0x3C:
        x = (fd << 2) | (op & 3)
        if x < 0x10:
            return arith(['add', 'sub', 'madd', 'msub'][x >> 2], bc(x & 3), 'acc')
        if 0x18 <= x < 0x1C:
            return arith('mul', bc(x & 3), 'acc')
        if 0x10 <= x < 0x18:
            sh = (0, 4, 12, 15)[x & 3]
            # all four lanes at once (VuFtoi4/VuItof4: the scalar forms' bits), dest's lanes blended in
            lanes4 = sum(1 << j for j in range(4) if dest & (8 >> j))
            fn4 = '_mm_castsi128_ps(VuFtoi4(v.vf[%d], %d.0f))' % (fs, 1 << sh) if (x >> 2) & 1 else 'VuItof4(v.vf[%d], %d.0f)' % (fs, 1 << sh)
            comp = 'Vf ut; _mm_storeu_ps(ut.f, _mm_blend_ps(_mm_loadu_ps(v.vf[%d].f), %s, %d));' % (ft, fn4, lanes4)
            commit = ('v.vf[%d] = ut; v.vfReady[%d] = v.cyc + 4;' % (ft, ft)) if ft else ''
            return 'VuStall(v, %d);' % fs, comp, commit
        if x == 0x1D:
            comp = 'Vf ut = v.vf[%d]; for (int j = 0; j < 4; j++) if (%d & (8 >> j)) ut.f[j] = std::fabs(VuInExact(v.vf[%d].f[j]));' % (ft, dest, fs)
            return 'VuStall(v, %d);' % fs, comp, ('v.vf[%d] = ut; v.vfReady[%d] = v.cyc + 4;' % (ft, ft)) if ft else ''
        if x == 0x1F:
            return 'VuStall(v, %d); VuStall(v, %d);' % (fs, ft), 'const Vf us = v.vf[%d]; const uint32_t uw = v.vf[%d].u[3];' % (fs, ft), 'VuClip(v, us, uw);'
        aq = {0x1C: ('mul', 'Q'), 0x1E: ('mul', 'I'), 0x20: ('add', 'Q'), 0x21: ('madd', 'Q'),
              0x22: ('add', 'I'), 0x23: ('madd', 'I'), 0x24: ('sub', 'Q'), 0x25: ('msub', 'Q'),
              0x26: ('sub', 'I'), 0x27: ('msub', 'I')}
        if x in aq:
            n, r = aq[x]
            return arith(n, 'VuIn(v.i)', 'acc') if r == 'I' else _q(arith(n, 'qv', 'acc'))
        a3 = {0x28: 'add', 0x29: 'madd', 0x2A: 'mul', 0x2C: 'sub', 0x2D: 'msub'}
        if x in a3:
            return arith(a3[x], vec, 'acc')
        if x == 0x2E:  # opmula ACC = fs.yzx * ft.zxy
            return ('VuStall(v, %d); VuStall(v, %d);' % (fs, ft),
                    '__m128 ut = VuOpm(v.vf[%d], v.vf[%d]);' % (fs, ft),
                    'VuWriteOpm(v, &v.acc, -1, ut);')
        if x == 0x2F:
            return '', '', ''
    raise Unsupported('upper %08x' % w)


def _q(t):
    r, c, m = t
    return r, 'const float qv = VuQ(v); ' + c, m


# ---------------------------------------------------------------- lower ----
# returns (code, branch) where branch = None or (kind, target_expr_or_addr, cond_expr, link)
def lower(w, pc):
    dest = dest_of(w)
    it, is_, id_ = w >> 16 & 31, w >> 11 & 31, w >> 6 & 31
    it &= 15; is_ &= 15; id_ &= 15
    ft, fs = w >> 16 & 31, w >> 11 & 31
    imm11 = sx(w & 0x7FF, 11)
    imm15 = ((w >> 10) & 0x7800) | (w & 0x7FF)
    imm24 = w & 0xFFFFFF
    imm12 = ((w >> 10) & 0x800) | (w & 0x7FF)
    fsf, ftf = w >> 21 & 3, w >> 23 & 3
    tgt = (pc + 8 + imm11 * 8) & 0x3FFF
    op = w >> 25
    L = lanes(dest)

    # LQ/SQ move the quadword as one 16-byte load and store (lanes not written blended in): four
    # 4-byte stores read back by the next instruction's 16-byte load stalled store forwarding
    blend = sum(1 << j for j in L)

    def move(dst, src):
        if blend == 15:
            return '_mm_storeu_ps(%s, _mm_loadu_ps(%s));' % (dst, src)
        return '_mm_storeu_ps(%s, _mm_blend_ps(_mm_loadu_ps(%s), _mm_loadu_ps(%s), %d));' % (dst, dst, src, blend)

    def load(addr):
        if ft == 0:
            return ''
        return '{ const Vf& m = VuMem(v, %s); %s }' % (addr, move('v.vf[%d].f' % ft, 'm.f'))

    def store(addr):
        return 'VuStall(v, %d); { Vf& m = VuMem(v, %s); %s }' % (fs, addr, move('m.f', 'v.vf[%d].f' % fs))

    if op == 0x00: return load('v.vi[%d] + %d' % (is_, imm11)), None
    if op == 0x01: return store('v.vi[%d] + %d' % (it, imm11)), None
    if op == 0x04: return 'VuSetVi(v, %d, VuMem(v, v.vi[%d] + %d).u[%d] & 0xFFFF);' % (it, is_, imm11, L[0]), None
    if op == 0x05: return '{ Vf& m = VuMem(v, v.vi[%d] + %d); %s }' % (is_, imm11, ' '.join('m.u[%d] = v.vi[%d];' % (j, it) for j in L)), None
    if op == 0x08: return 'VuSetVi(v, %d, v.vi[%d] + %d);' % (it, is_, imm15), None
    if op == 0x09: return 'VuSetVi(v, %d, v.vi[%d] - %d);' % (it, is_, imm15), None
    if op == 0x10: return 'VuSetViFlag(v, 1, (v.clip.Read(v.cyc) & 0xFFFFFF) == 0x%06X);' % imm24, None
    if op == 0x11: return 'v.clip.Push(v.cyc, 0x%06X);' % imm24, None
    if op == 0x12: return 'VuSetViFlag(v, 1, (v.clip.Read(v.cyc) & 0x%06X) != 0);' % imm24, None
    if op == 0x13: return 'VuSetViFlag(v, 1, ((v.clip.Read(v.cyc) | 0x%06X) & 0xFFFFFF) == 0xFFFFFF);' % imm24, None
    if op == 0x14: return 'VuSetViFlag(v, %d, (v.stat.Read(v.cyc) & 0xFFF) == 0x%03X);' % (it, imm12), None
    if op == 0x15: return 'v.stat.Push(v.cyc, (v.stat.Latest() & 0x3F) | 0x%03X);' % (imm12 & 0xFC0), None
    if op == 0x16: return 'VuSetViFlag(v, %d, v.stat.Read(v.cyc) & 0x%03X);' % (it, imm12), None
    if op == 0x17: return 'VuSetViFlag(v, %d, v.stat.Read(v.cyc) | 0x%03X);' % (it, imm12), None
    if op == 0x18: return 'VuSetViFlag(v, %d, (v.mac.Read(v.cyc) & 0xFFFF) == v.vi[%d]);' % (it, is_), None
    if op == 0x1A: return 'VuSetViFlag(v, %d, v.mac.Read(v.cyc) & v.vi[%d]);' % (it, is_), None
    if op == 0x1B: return 'VuSetViFlag(v, %d, v.mac.Read(v.cyc) | v.vi[%d]);' % (it, is_), None
    if op == 0x1C: return 'VuSetViFlag(v, %d, v.clip.Read(v.cyc) & 0xFFF);' % it, None
    if op == 0x20: return '', ('b', tgt, 'true', None)
    if op == 0x21: return '', ('b', tgt, 'true', it)
    if op == 0x24: return '', ('jr', 'v.vi[%d] * 8u' % is_, 'true', None)
    if op == 0x25: return '', ('jr', 'v.vi[%d] * 8u' % is_, 'true', it)
    if op == 0x28: return '', ('b', tgt, 'VuBr(v, %d) == VuBr(v, %d)' % (it, is_), None)
    if op == 0x29: return '', ('b', tgt, 'VuBr(v, %d) != VuBr(v, %d)' % (it, is_), None)
    br1 = {0x2C: '<', 0x2D: '>', 0x2E: '<=', 0x2F: '>='}
    if op in br1: return '', ('b', tgt, 'VuBr(v, %d) %s 0' % (is_, br1[op]), None)
    if op == 0x40:
        f = w & 63
        if f == 0x30: return 'VuSetVi(v, %d, v.vi[%d] + v.vi[%d]);' % (id_, is_, it), None
        if f == 0x31: return 'VuSetVi(v, %d, v.vi[%d] - v.vi[%d]);' % (id_, is_, it), None
        if f == 0x32: return 'VuSetVi(v, %d, v.vi[%d] + %d);' % (it, is_, sx(w >> 6 & 31, 5)), None
        if f == 0x34: return 'VuSetVi(v, %d, v.vi[%d] & v.vi[%d]);' % (id_, is_, it), None
        if f == 0x35:
            if id_ == 0: return '', None
            return 'VuSetVi(v, %d, v.vi[%d] | v.vi[%d]);' % (id_, is_, it), None
        if f >= 0x3C:
            x = ((w >> 6 & 31) << 2) | (f & 3)
            if x == 0x30:
                if ft == 0: return '', None
                return 'VuStall(v, %d); %s' % (fs, ' '.join('v.vf[%d].u[%d] = v.vf[%d].u[%d];' % (ft, j, fs, j) for j in L)), None
            if x == 0x31:
                if ft == 0: return '', None
                return 'VuStall(v, %d); { const Vf s = v.vf[%d]; %s }' % (fs, fs, ' '.join('v.vf[%d].u[%d] = s.u[%d];' % (ft, j, (j + 1) & 3) for j in L)), None
            if x == 0x34: return load('v.vi[%d]' % is_) + ' VuSetVi(v, %d, v.vi[%d] + 1);' % (is_, is_), None
            if x == 0x35: return store('v.vi[%d]' % it) + ' VuSetVi(v, %d, v.vi[%d] + 1);' % (it, it), None
            if x == 0x36: return 'VuSetVi(v, %d, v.vi[%d] - 1); ' % (is_, is_) + load('v.vi[%d]' % is_), None
            if x == 0x37: return 'VuSetVi(v, %d, v.vi[%d] - 1); ' % (it, it) + store('v.vi[%d]' % it), None
            if x == 0x38:
                return ('VuStall(v, %d); VuStall(v, %d); { const float a = VuIn(v.vf[%d].f[%d]), b = VuIn(v.vf[%d].f[%d]); '
                        'VuDiv(v, b != 0.0f ? a / b : std::copysign(3.40282347e38f, (std::signbit(a) != std::signbit(b)) ? -1.0f : 1.0f), 7); }'
                        % (fs, ft, fs, fsf, ft, ftf)), None
            if x == 0x39:
                return 'VuStall(v, %d); VuDiv(v, std::sqrt(std::fabs(VuIn(v.vf[%d].f[%d]))), 7);' % (ft, ft, ftf), None
            if x == 0x3A:
                return ('VuStall(v, %d); VuStall(v, %d); { const float a = VuIn(v.vf[%d].f[%d]), b = std::sqrt(std::fabs(VuIn(v.vf[%d].f[%d]))); '
                        'VuDiv(v, b != 0.0f ? a / b : std::copysign(3.40282347e38f, a), 13); }' % (fs, ft, fs, fsf, ft, ftf)), None
            if x == 0x3B: return 'VuWaitQ(v);', None
            if x == 0x3C: return 'VuStall(v, %d); VuSetVi(v, %d, v.vf[%d].u[%d] & 0xFFFF);' % (fs, it, fs, fsf), None
            if x == 0x3D:
                if ft == 0: return '', None
                return ' '.join('v.vf[%d].i[%d] = int16_t(v.vi[%d]);' % (ft, j, is_) for j in L), None
            if x == 0x3E: return 'VuSetVi(v, %d, VuMem(v, v.vi[%d]).u[%d] & 0xFFFF);' % (it, is_, L[0]), None
            if x == 0x3F: return '{ Vf& m = VuMem(v, v.vi[%d]); %s }' % (is_, ' '.join('m.u[%d] = v.vi[%d];' % (j, it) for j in L)), None
            if x == 0x64:  # MFP
                if ft == 0: return '', None
                return '{ Vf pv; pv.f[0] = v.p; %s }' % ' '.join('v.vf[%d].u[%d] = pv.u[0];' % (ft, j) for j in L), None
            if x == 0x73:  # ERLENG: the programs wait for P (WAITP) before MFP, so it is set at once
                return ('VuStall(v, %d); { const float a = VuIn(v.vf[%d].f[0]), b = VuIn(v.vf[%d].f[1]), c = VuIn(v.vf[%d].f[2]); '
                        'const float l = std::sqrt(a * a + b * b + c * c); v.p = VuF(l != 0.0f ? 1.0f / l : 3.40282347e38f); }'
                        % (fs, fs, fs, fs)), None
            if x == 0x7B: return '', None  # WAITP
            if x == 0x68: return 'VuSetVi(v, %d, v.top);' % it, None
            if x == 0x69: return 'VuSetVi(v, %d, v.itop);' % it, None
            if x == 0x6C: return 'GifPath1(v.mem, v.vi[%d]);' % is_, None
    raise Unsupported('lower %08x at %04X' % (w, pc))


# ---------------------------------------------------------------- program ----
def decode(img, pc):
    lo, up = struct.unpack_from('<II', img, pc)
    reads, comp, commit = upper(up)
    if up >> 31 & 1:
        lcode, br = 'v.i = %s;' % float_lit(lo), None
    else:
        lcode, br = lower(lo, pc)
    return dict(pc=pc, up=up, lo=lo, reads=reads, comp=comp, commit=commit, lcode=lcode, br=br, e=bool(up >> 30 & 1))


def float_lit(u):
    return 'VuBits(0x%08Xu)' % u


# A branch reads the vi the pair just before it wrote as the old value (VuBr): bk names the vi a
# pair wrote. Only a branch needs it (it takes bk over as pbk), so only a pair that can run just
# before a branch (BK_RESET: the one in front of it, a delay slot whose jump lands on a branch or
# somewhere unknown (jr), and an E pair's delay slot, before the next program's first pair) starts
# bk afresh and keeps the old value of a vi it writes; elsewhere VuSetViNb writes the vi alone.
BK_RESET = set()


def pair_code(d):
    if d['br']:
        head = 'v.pbk = v.bk; v.pbkv = v.bkv; v.bk = -1; v.cyc++;'
    elif d['pc'] in BK_RESET:
        head = 'v.bk = -1; v.cyc++;'
    else:
        head = 'v.cyc++;'
    lcode = d['lcode']
    if not d['br'] and d['pc'] not in BK_RESET and lcode:
        lcode = lcode.replace('VuSetVi(v, ', 'VuSetViNb(v, ')
    parts = [head, d['reads'], '{', d['comp'], lcode, d['commit'], '}']
    return ' '.join(p for p in parts if p)


def reach(img, seeds):
    seen, queue, walked = {}, list(seeds), set()
    while queue:
        pc = queue.pop()
        while pc not in walked and 0 <= pc < len(img):
            d = seen.get(pc) or decode(img, pc)
            seen[pc] = d
            walked.add(pc)
            br = d['br']
            if d['e']:
                if pc + 8 not in seen:
                    seen[pc + 8] = decode(img, pc + 8)
                break
            if br:
                kind, tgt, cond, link = br
                if pc + 8 not in seen:
                    seen[pc + 8] = decode(img, pc + 8)
                if link is not None:
                    queue.append(pc + 16)  # return point, reached through jr
                if kind == 'b':
                    queue.append(tgt)
                    if cond == 'true':
                        break
                    queue.append(pc + 16)
                    break
                break  # jr
            pc += 8
    return seen, walked


def walk_ok(img, seed):
    """True if every pair reachable from seed decodes and emits (no Unsupported, no fall-off)."""
    try:
        seen, walked = reach(img, [seed])
        for pc in walked:
            d = seen[pc]
            pair_code(d)
            if d['e'] or d['br']:
                nxt = seen[pc + 8]
                pair_code(nxt)
                if d['br'] and (nxt['br'] or nxt['e']):
                    return False
                if d['br'] and d['br'][0] == 'b' and d['br'][1] not in walked:
                    return False
                if d['br'] and d['br'][3] is not None and pc + 16 not in walked:
                    return False
                if d['br'] and d['br'][0] == 'b' and d['br'][2] != 'true' and pc + 16 not in walked:
                    return False
            elif pc + 8 not in walked:
                return False
        return True
    except Exception:
        return False


def flag_liveness(seen, walked):
    """Which pairs' MAC flag results can be read (a pair from which an FMAND/FMEQ/FMOR is reachable;
    a jr reaches anything), and whether anything reads the status flag at all. The other pairs skip
    the flag bookkeeping, which is most of a translated pair's cost."""
    nodes = set(walked) | {pc + 8 for pc in walked if seen[pc]['br'] or seen[pc]['e']}
    readers = {pc for pc in nodes if 'v.mac.Read' in seen[pc]['lcode']}
    stat_read = any('v.stat.Read' in seen[pc]['lcode'] for pc in nodes)
    succ = {}
    for pc in walked:
        d = seen[pc]
        if d['e']:
            succ[pc] = [pc + 8]
            succ.setdefault(pc + 8, [])
        elif d['br']:
            kind, tgt, cond, link = d['br']
            succ[pc] = [pc + 8]
            out = None if kind == 'jr' else [tgt] + ([] if cond == 'true' else [pc + 16])
            prev = succ.get(pc + 8, [])
            succ[pc + 8] = None if out is None or prev is None else prev + out
        else:
            if succ.get(pc) is None and pc in succ:
                continue
            succ[pc] = succ.get(pc, []) + [pc + 8]
    # A read sees one of the last 8 MAC writes (FlagHist's depth): a pair is live when a reader is
    # reachable with at most 7 other MAC writes in between. Dropping the dead ones leaves those 8
    # (all live) as the newest 8 in the history, so the reads see the same values.
    writes = {pc for pc in nodes if 'VuWrite(v, ' in seen[pc]['commit'] or 'VuWriteOpm(v, ' in seen[pc]['commit']}
    INF = 1 << 30
    need = {pc: (0 if pc in readers else INF) for pc in succ}
    changed = True
    while changed:
        changed = False
        for pc, out in succ.items():
            if pc in readers:
                continue
            if out is None:
                best = 0 if readers else INF  # jr: any pair can come next
            else:
                best = min([0 if o in readers else need.get(o, INF) + (o in writes) for o in out] + [INF])
            if best < need[pc]:
                need[pc] = best
                changed = True
    live = {pc for pc, n in need.items() if n <= 7}
    return live, stat_read


def flags_of(code, mac, stat):
    """A pair's code with the MAC (status) flag updates dropped when nothing can read them, and the
    lane loops written out (MSVC keeps them as loops)."""
    t = '%s, %s' % ('true' if mac else 'false', 'true' if stat else 'false')
    code = re.sub(r'VuWrite\(v, (&v\.(?:vf\[\d+\]|acc)), (-?\d+), (\d+), ut\);',
                  lambda m: 'VuWriteD<%s, %s>(v, %s, %s, ut);' % (t, m.group(3), m.group(1), m.group(2)), code)
    code = code.replace('VuWriteOpm(v, ', 'VuWriteOpmT<%s>(v, ' % t)
    return unroll(code)


def unroll(code):
    """for (int j = 0; j < 4; j++) { if (!(D & (8 >> j))) continue; BODY } and
    for (int j = 0; j < 4; j++) if (D & (8 >> j)) STMT; -> BODY / STMT once per lane of D."""
    def lanes_of(d, body):
        return ' '.join('{ %s }' % re.sub(r'\bj\b', str(j), body) for j in range(4) if int(d) & (8 >> j))
    code = re.sub(r'for \(int j = 0; j < 4; j\+\+\) \{ if \(!\((\d+) & \(8 >> j\)\)\) continue; ([^{}]*) \}',
                  lambda m: lanes_of(m.group(1), m.group(2)), code)
    code = re.sub(r'for \(int j = 0; j < 4; j\+\+\) if \((\d+) & \(8 >> j\)\) ([^;{}]*;)',
                  lambda m: lanes_of(m.group(1), m.group(2)), code)
    return code


def table_entries(img):
    out, pc = [], 0x1B08
    while pc + 8 <= len(img):
        lo, up = struct.unpack_from('<II', img, pc)
        if (lo >> 25) != 0x21:  # bal
            break
        out.append(pc)
        pc += 0x28
    return out


# VU_LOCAL_CYC: the timing helpers take the chunk's local cycle count after v
CYC_HELPERS = re.compile(r'\b(VuStall|VuQ|VuWaitQ|VuDiv|VuWriteRaw|VuWriteT<[^>]*>|VuWrite|VuWriteD<[^>]*>|VuWriteOpmT<[^>]*>|VuWriteOpm|VuClip)\(v([,)])')


def local_cyc_line(line):
    line = CYC_HELPERS.sub(lambda m: '%s(v, cyc%s' % (m.group(1), m.group(2)), line)
    return line.replace('v.cyc', 'cyc')


def main(argv):
    name = 'Vu1Exec'  # --name Vu0Exec: the VU0 image (src/hal/vu0_gen.cpp), entries are its vcallms targets
    if '--name' in argv:
        k = argv.index('--name')
        name = argv[k + 1]
        argv = argv[:k] + argv[k + 2:]
    img = open(argv[0], 'rb').read()
    img += b'\0' * (0x4000 - len(img))
    seeds = [int(a, 0) for a in argv[2:]]
    if not seeds:
        # each table entry is "bal init" and can also be entered one pair later (no init)
        for pc in table_entries(img):
            seeds += [pc, pc + 8]
        # the routines below the table are entered through ITOP (jr vi1) with addresses the
        # game keeps in its data, so every pair there can be an entry
        seeds += range(0x58, 0x1B08, 8)
        # programs above the table (3D50, 3EA0, ...) are entered by MSCAL immediates: seed every
        # remaining pair and keep only the ones whose whole walk translates (data pairs are dropped)
        have = set(seeds)
        for pc in range(0, 0x4000, 8):
            if pc not in have and walk_ok(img, pc):
                seeds.append(pc)
    # the entries load the address of their program into vi15 (iaddiu vi15, vi0, n) and the
    # common code jumps through it: those are code too
    while True:
        seen, walked = reach(img, seeds)
        more = set()
        for pc in walked:
            w = struct.unpack_from('<I', img, pc)[0]
            if (w >> 25) == 0x08 and ((w >> 16) & 31) == 15 and ((w >> 11) & 31) == 0:
                t = (((w >> 10) & 0x7800) | (w & 0x7FF)) * 8
                if t not in walked and t < len(img):
                    more.add(t)
        if not more:
            break
        seeds += sorted(more)
    labels = sorted(walked)
    for pc in labels:
        d = seen[pc]
        if d['br']:
            kind, tgt = d['br'][0], d['br'][1]
            BK_RESET.add(pc - 8)
            if kind == 'jr' or not isinstance(tgt, int) or tgt not in seen or seen[tgt]['br']:
                BK_RESET.add(pc + 8)
        if d['e']:
            BK_RESET.add(pc + 8)
    mac_live, stat_read = flag_liveness(seen, walked)
    # MSVC compiles one huge function without optimization (everything spilled, lane loops kept):
    # the pairs go into chunk functions of ~CHUNK labels, split where control does not fall
    # through. A chunk returns 0 to go on at jt (a label in another chunk, or a jr target),
    # 1 when the program ended (jt = the address after it), 2 for an address it has no code for.
    body = {}
    for pc in labels:
        d = seen[pc]
        out = [flags_of(pair_code(d), pc in mac_live, stat_read)]
        if d['e']:
            nxt = seen[pc + 8]
            out.append(flags_of(pair_code(nxt), pc + 8 in mac_live, stat_read))
            out.append('{ jt = 0x%04X; return 1; }' % (pc + 16))
            body[pc] = (out, True)
            continue
        if d['br']:
            kind, tgt, cond, link = d['br']
            nxt = seen[pc + 8]
            if nxt['br'] or nxt['e']:
                raise Unsupported('branch in delay slot at %04X' % pc)
            pre = []
            if kind == 'jr':
                pre.append('{ const uint32_t tj = %s;' % tgt)
            else:
                pre.append('{ const bool tk = %s;' % cond)
            if link is not None:
                pre.append('VuSetVi(v, %d, 0x%X);' % (link, (pc + 16) // 8))
            out.append(' '.join(pre))
            out.append(flags_of(pair_code(nxt), pc + 8 in mac_live, stat_read))
            if kind == 'jr':
                out.append('jt = tj; return 0; }')
            elif cond == 'true':
                out.append('(void)tk; goto L_%04X; }' % tgt)
            else:
                out.append('if (tk) goto L_%04X; goto L_%04X; }' % (tgt, pc + 16))
            body[pc] = (out, kind == 'jr' or cond == 'true')
            continue
        if pc + 8 not in walked:
            raise Unsupported('falls off reachable code at %04X' % pc)
        out.append('goto L_%04X;' % (pc + 8))
        body[pc] = (out, False)
    # A chunk is not ended inside a loop (a goto back to an earlier label crossing the split, in
    # label order) unless it would pass MAX_CHUNK: each pass of a loop split across two chunks
    # went out through the dispatcher and back (~8 million chunk calls a second in a race).
    CHUNK, MAX_CHUNK = 48, 8 * 48
    index = {pc: k for k, pc in enumerate(labels)}
    looped = [0] * (len(labels) + 1)  # looped[k]: back edges crossing the split before labels[k]
    for k, pc in enumerate(labels):
        for line in body[pc][0]:
            for m in re.finditer(r'goto L_([0-9A-F]{4});', line):
                t = index.get(int(m.group(1), 16))
                if t is not None and t < k:
                    looped[t + 1] += 1
                    looped[k + 1] -= 1
    for k in range(1, len(looped)):
        looped[k] += looped[k - 1]
    chunks, cur = [], []
    for k, pc in enumerate(labels):
        if cur and (len(cur) >= MAX_CHUNK or (len(cur) >= CHUNK and not looped[k] and (len(cur) >= 2 * CHUNK or body[labels[k - 1]][1]))):
            chunks.append(cur)
            cur = []
        cur.append(pc)
    if cur:
        chunks.append(cur)
    L = ['// Generated by tools/vu1_translate.py from %s: do not edit.' % argv[0].replace('\\', '/'),
         '// Entries: %s' % ' '.join('%04X' % s for s in seeds),
         # VU1 runs on its own thread with DAZ/FTZ set (src/hal/vu1.cpp); VU0 on the EE's does not
         *(['#define VU_DAZ 1', '#define VU_LOCAL_CYC 1'] if name == 'Vu1Exec' else []),
         '#include "hal/vu1_rt.h"', '',
         '#ifdef _MSC_VER',
         '#pragma warning(disable : 4102) // unreferenced label',
         '#else',
         '#pragma clang diagnostic ignored "-Wunused-label"',
         '#endif',
         'namespace hal', '{', 'namespace', '{']
    local_cyc = name == 'Vu1Exec'
    owner = {}
    for c, pcs in enumerate(chunks):
        for pc in pcs:
            owner[pc] = c
    for c, pcs in enumerate(chunks):
        mine = set(pcs)
        L += ['uint32_t %s_%d(Vu1& v, uint32_t& jt)' % (name, c), '{']
        if local_cyc:
            # the cycle count in a local (VU_LOCAL_CYC, src/hal/vu1_rt.h), back in v at every return
            L += ['    uint32_t cyc = v.cyc;', '    struct CycBack', '    {', '        Vu1& v;', '        const uint32_t& c;',
                  '        ~CycBack() { v.cyc = c; }', '    } cycBack{ v, cyc };']
        L += ['    switch (jt)', '    {']
        L += ['    case 0x%04X: goto L_%04X;' % (pc, pc) for pc in pcs]
        L += ['    default: return 2;', '    }']
        for k, pc in enumerate(pcs):
            L.append('L_%04X:' % pc)
            out = body[pc][0]
            for i, line in enumerate(out):
                # a trailing goto to the next label is the fall-through
                if i == len(out) - 1 and line == 'goto L_%04X;' % (pc + 8) and k + 1 < len(pcs) and pcs[k + 1] == pc + 8:
                    continue
                line = re.sub(r'goto L_([0-9A-F]{4});', lambda m: m.group(0) if int(m.group(1), 16) in mine
                              else '{ jt = 0x%s; return 0; }' % m.group(1), line)
                if local_cyc:
                    line = local_cyc_line(line)
                L.append('    ' + line)
        L += ['}']
    L += ['const uint8_t kChunkOf[0x800] = {']
    row = [owner.get(a * 8, 255) for a in range(0x800)]
    for k in range(0, 0x800, 32):
        L.append('    ' + ', '.join(str(x) for x in row[k:k + 32]) + ',')
    L += ['};', '}', '', 'uint32_t %s(Vu1& v, uint32_t pc)' % name, '{', '    uint32_t jt = pc;', '    for (;;)', '    {',
          '        uint32_t r = 2;', '        switch (jt < 0x4000 && !(jt & 7) ? kChunkOf[jt >> 3] : 255)', '        {']
    L += ['        case %d: r = %s_%d(v, jt); break;' % (c, name, c) for c in range(len(chunks))]
    L += ['        default: break;', '        }', '        if (r == 1)', '            return jt;',
          '        if (r == 2)', '        {', '            v.bad = jt;', '            return 0xFFFFFFFFu;', '        }', '    }', '}', '}', '']
    # Operands that are always in range need no clamp (VuIn/VuIn4 only change exponent 255): ACC
    # is only written through VuWrite/VuWriteOpm, which clamp, and vf0 is never written (stores to
    # register 0 are skipped) beyond MsCal's w = 1.0.
    text = '\n'.join(L)
    if name == 'Vu1Exec':
        # A register only ever written with a clamped result (FMAC/OPM writes, ITOF: never exponent
        # 255) is read without the clamp too: VuF4 leaves its values as they are. Anything else
        # writing it (loads, moves, FTOI, MAX/MINI, MFIR, ...) keeps every read clamped. VU1's
        # registers are written by its own code alone (vf0's w = 1.0 by MsCal), not by the EE.
        raw = set()
        for pc in labels:
            d = seen[pc]
            commit, comp = d['commit'] or '', d['comp'] or ''
            for m in re.finditer(r'(\w+)\(v, &v\.vf\[(\d+)\]', commit):
                if m.group(1) not in ('VuWrite', 'VuWriteOpm'):
                    raw.add(int(m.group(2)))
            for m in re.finditer(r'v\.vf\[(\d+)\] = ut;', commit):
                if 'VuItof4' not in comp and 'std::fabs(VuInExact' not in comp:
                    raw.add(int(m.group(1)))
            rest = re.sub(r'\w+\(v, &v\.vf\[\d+\][^;]*;', '', commit)
            rest = re.sub(r'v\.vf\[\d+\] = ut;', '', rest)
            for code in (d['lcode'] or '', rest, comp):
                for m in re.finditer(r'&v\.vf\[(\d+)\]|v\.vf\[(\d+)\](?:\.[fui]\[[^\]]*\])?\s*=(?!=)|'
                                     r'_mm_store\w*\((?:reinterpret_cast<__m128i\*>\()?v\.vf\[(\d+)\]', code):
                    raw.add(int(next(g for g in m.groups() if g)))
        clamped = [r for r in range(1, 32) if r not in raw]
        for r in clamped:
            text = text.replace('VuIn4(v.vf[%d])' % r, '_mm_loadu_ps(v.vf[%d].f)' % r)
            text = re.sub(r'VuIn\(v\.vf\[%d\]\.f\[(\d)\]\)' % r, r'v.vf[%d].f[\1]' % r, text)
        print('registers only written clamped (their reads unclamped): %s' % ' '.join(map(str, clamped)))
        # vi reads as 16-bit loads (VuVi, src/hal/vu1_rt.h: a widened read stalls on the store before it)
        text = re.sub(r'v\.vi\[(\d+)\]', r'VuVi(v, \1)', text)
    for a, b in (('VuIn4(v.acc)', '_mm_loadu_ps(v.acc.f)'), ('VuIn(v.acc.f[j])', 'v.acc.f[j]'), ('VuIn4(v.vf[0])', '_mm_loadu_ps(v.vf[0].f)')):
        text = text.replace(a, b)
    text = re.sub(r'VuIn\(v\.vf\[0\]\.f\[(\d)\]\)', r'v.vf[0].f[\1]', text)
    open(argv[1], 'w', newline='\n').write(text)
    print('%d entries, %d instruction pairs in %d chunks -> %s; MAC flags live in %d pairs, status flag %s' % (
        len(seeds), len(labels), len(chunks), argv[1], len(mac_live), 'read' if stat_read else 'never read'))


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1:])
