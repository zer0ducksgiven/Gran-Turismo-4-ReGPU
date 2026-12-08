/* ee_fpu_inline.h: the EE FPU's add, subtract, multiply and conversions, bit for bit (see ee_fpu.c for
 * the model), inlined into the translated code: as out-of-line calls they were 45% of a Spec II race
 * step's EE time (retail inlines its twins, src/game/runtime/ee_float.c, the same way). Included by
 * ee_ctx.h unless GT4S_FPU_FAST. div, sqrt and rsqrt stay in ee_fpu.c. */
#pragma once
#include <stdint.h>

#define GT4S_EXP(x) (((x) >> 23) & 0xFFu)
#define GT4S_MANT(x) (((x) & 0x7FFFFFu) | 0x800000u)


GT4S_INLINE uint32_t gt4s_ee_doadd(uint32_t a, uint32_t b)
{
    int32_t ea = (int32_t)GT4S_EXP(a), eb = (int32_t)GT4S_EXP(b);
    if (ea < eb) { uint32_t t = a; a = b; b = t; int32_t te = ea; ea = eb; eb = te; }
    const int32_t r = ea - eb;
    if (r >= 25) return a;
    int32_t ma = (int32_t)GT4S_MANT(a), mb = (int32_t)GT4S_MANT(b);
    if (a >> 31) ma = -ma;
    if (b >> 31) mb = -mb;
    const int32_t man = (int32_t)((uint32_t)ma << 6) + ((int32_t)((uint32_t)mb << 6) >> r);
    if (man == 0) return 0;
    const uint32_t sign = (uint32_t)man & 0x80000000u;
    uint32_t am = man < 0 ? (uint32_t)-man : (uint32_t)man;
    int32_t e = ea - 6;
    const int lz = __builtin_clz(am);
    const int amount = lz <= 8 ? 0 : lz <= 16 ? 8 : lz <= 24 ? 16 : 24;
    e -= amount;
    am <<= amount;
    const int msb = 31 - __builtin_clz(am >> 23);
    e += msb;
    am >>= msb;
    if (e > 255) return sign | 0x7FFFFFFFu;
    if (e < 1) return sign;
    return sign | ((uint32_t)e << 23) | (am & 0x7FFFFFu);
}

GT4S_INLINE uint32_t gt4s_fadd(uint32_t a, uint32_t b)
{
    const uint32_t ea = GT4S_EXP(a), eb = GT4S_EXP(b);
    if (!ea || !eb) {
        if (ea) return a;
        if (eb) return b;
        return (a & b) & 0x80000000u; /* -0 only when both are negative */
    }
    const int32_t d = (int32_t)ea - (int32_t)eb;
    if (d >= 1 && d <= 24) b &= 0xFFFFFFFFu << (d - 1);
    else if (d <= -1 && d >= -24) a &= 0xFFFFFFFFu << (-d - 1);
    return gt4s_ee_doadd(a, b);
}

GT4S_INLINE uint32_t gt4s_fsub(uint32_t a, uint32_t b) { return gt4s_fadd(a, b ^ 0x80000000u); }

/* one radix-4 Booth partial product (digit k of b) of a, 32 bits wide, and its negate bit */
static inline uint32_t gt4s_ee_booth(uint32_t a, uint32_t b, int k, uint32_t *neg)
{
    const uint32_t t = (k == 0 ? b << 1 : b >> (2 * k - 1)) & 7;
    uint32_t p = a << (2 * k);
    *neg = 0;
    if (t == 3 || t == 4) p += p;
    if (t >= 4 && t <= 6) { p ^= 0xFFFFFFFFu << (2 * k); *neg = 1u << (2 * k); }
    return (t == 0 || t == 7) ? 0 : p;
}
static inline void gt4s_ee_add3(uint32_t x, uint32_t y, uint32_t z, uint32_t *lo, uint32_t *hi)
{
    const uint32_t u = x ^ y;
    *lo = u ^ z;
    *hi = ((u & z) | (x & y)) << 1;
}
/* 24 x 24 mantissa product as the EE multiplier forms it */
static __attribute__((noinline)) uint64_t gt4s_ee_mul_mant(uint32_t a, uint32_t b)
{
    uint32_t d[8], n[8], l0, h0, l1, h1, l2, h2, l3, h3, l4, h4, l5, h5;
    for (int k = 0; k < 8; k++) d[k] = gt4s_ee_booth(a, b, k, &n[k]);
    gt4s_ee_add3(d[1], d[2], d[3], &l0, &h0);
    gt4s_ee_add3(d[4] & ~0x7FFu, d[5] & ~0xFFFu, d[6], &l1, &h1);
    h1 |= n[6] | (d[5] & 0x800);
    d[7] |= (d[5] & 0x400) + n[5];
    gt4s_ee_add3(d[0], l0, h0, &l2, &h2);
    gt4s_ee_add3(d[7], l1, h1, &l3, &h3);
    gt4s_ee_add3(h2, l3, h3, &l4, &h4);
    gt4s_ee_add3(l2, l4, h4, &l5, &h5);
    h5 += n[7];
    const uint32_t sum = (l5 & 0xFFFF8000u) + (h5 & 0xFFFF8000u);
    const uint64_t full = (uint64_t)a * b;
    return full - ((sum ^ (uint32_t)full) & 0x8000);
}

GT4S_INLINE uint32_t gt4s_fmul(uint32_t x, uint32_t y)
{
    const uint32_t ex = GT4S_EXP(x), ey = GT4S_EXP(y);
    const uint32_t sign = (x ^ y) & 0x80000000u;
    if (!ex || !ey) return sign;
    int32_t e = (int32_t)(ex + ey) - 127;
    const uint32_t a = GT4S_MANT(x), b = GT4S_MANT(y);
    uint64_t p = (uint64_t)a * b;
    /* the tree's correction takes 2^15 off at most: it reaches the kept bits (23 up) only through a
       borrow, when bits 15..22 are all clear, and never when b's low 16 bits are clear (checked for
       every a and b: 1.0, 0.5 and the like as b are common) */
    if (!(p & 0x7F8000u) && (b & 0xFFFFu)) p = gt4s_ee_mul_mant(a, b);
    uint32_t m = (uint32_t)(p >> 23);
    if (m > 0xFFFFFFu) m >>= 1, e++;
    if (e > 255) return sign | 0x7FFFFFFFu;
    if (e < 1) return sign;
    return sign | ((uint32_t)e << 23) | (m & 0x7FFFFFu);
}

/* cvt.s.w: exact below 2^24; above, the EE truncates */
GT4S_INLINE uint32_t gt4s_cvtsw(int32_t v)
{
    if (!v) return 0;
    const uint32_t sign = v < 0 ? 0x80000000u : 0;
    uint32_t m = v < 0 ? (uint32_t)-v : (uint32_t)v;
    const int top = 31 - __builtin_clz(m);
    if (top > 23) m >>= top - 23;
    else m <<= 23 - top;
    return sign | ((uint32_t)(127 + top) << 23) | (m & 0x7FFFFFu);
}

/* cvt.w.s: truncates; from 2^31 up it saturates by sign */
GT4S_INLINE int32_t gt4s_cvtws(uint32_t a)
{
    if ((a & 0x7F800000u) > 0x4E800000u) return (a >> 31) ? (int32_t)0x80000000u : 0x7FFFFFFF;
    const int32_t e = (int32_t)GT4S_EXP(a) - 150;
    if (e < -23) return 0;
    const uint32_t m = GT4S_MANT(a);
    const int32_t v = e >= 0 ? (int32_t)(m << e) : (int32_t)(m >> -e);
    return (a >> 31) ? -v : v;
}
