/* ee_fpu.c: the EE FPU's single-precision arithmetic, bit for bit, on raw float bits, for the Spec II
 * whole-program recompilation (ee_ctx.h's gt4s_f* calls).
 *
 * The EE is not IEEE: no infinity or NaN (exponent 255 is an ordinary number, overflow saturates to
 * +-0x7FFFFFFF), exponent 0 is zero, every operation truncates.  add/sub mask the smaller operand
 * before aligning; mul is the exact product less a Booth-tree correction at bit 15; div and sqrt are
 * 25 digits of radix-2 SRT.  This is the model of src/game/runtime/ee_float.c and game_native.c
 * (themselves from the hardware description in PCSX2's soft-float work), made self-contained here so
 * the Spec II build does not depend on retail's runtime objects.  tools/ee_float.py is the Python twin.
 * Replays store only inputs and re-run the physics, so these must match the hardware to the last bit.
 *
 * Build: part of the Spec II runtime; no dependencies besides <stdint.h>. */
#include <stdint.h>
#include "ee_ctx.h"

typedef uint32_t u32;
typedef int32_t s32;
typedef uint64_t u64;

#define EXP(x) (((x) >> 23) & 0xFFu)
#define MANT(x) (((x) & 0x7FFFFFu) | 0x800000u)

static u32 ee_doadd(u32 a, u32 b)
{
    s32 ea = (s32)EXP(a), eb = (s32)EXP(b);
    if (ea < eb) { u32 t = a; a = b; b = t; s32 te = ea; ea = eb; eb = te; }
    const s32 r = ea - eb;
    if (r >= 25) return a;
    s32 ma = (s32)MANT(a), mb = (s32)MANT(b);
    if (a >> 31) ma = -ma;
    if (b >> 31) mb = -mb;
    const s32 man = (s32)((u32)ma << 6) + ((s32)((u32)mb << 6) >> r);
    if (man == 0) return 0;
    const u32 sign = (u32)man & 0x80000000u;
    u32 am = man < 0 ? (u32)-man : (u32)man;
    s32 e = ea - 6;
    const int lz = __builtin_clz(am);
    const int amount = lz <= 8 ? 0 : lz <= 16 ? 8 : lz <= 24 ? 16 : 24;
    e -= amount;
    am <<= amount;
    const int msb = 31 - __builtin_clz(am >> 23);
    e += msb;
    am >>= msb;
    if (e > 255) return sign | 0x7FFFFFFFu;
    if (e < 1) return sign;
    return sign | ((u32)e << 23) | (am & 0x7FFFFFu);
}

uint32_t gt4s_fadd(uint32_t a, uint32_t b)
{
    const u32 ea = EXP(a), eb = EXP(b);
    if (!ea || !eb) {
        if (ea) return a;
        if (eb) return b;
        return (a & b) & 0x80000000u; /* -0 only when both are negative */
    }
    const s32 d = (s32)ea - (s32)eb;
    if (d >= 1 && d <= 24) b &= 0xFFFFFFFFu << (d - 1);
    else if (d <= -1 && d >= -24) a &= 0xFFFFFFFFu << (-d - 1);
    return ee_doadd(a, b);
}

uint32_t gt4s_fsub(uint32_t a, uint32_t b) { return gt4s_fadd(a, b ^ 0x80000000u); }

/* one radix-4 Booth partial product (digit k of b) of a, 32 bits wide, and its negate bit */
static u32 ee_booth(u32 a, u32 b, int k, u32 *neg)
{
    const u32 t = (k == 0 ? b << 1 : b >> (2 * k - 1)) & 7;
    u32 p = a << (2 * k);
    *neg = 0;
    if (t == 3 || t == 4) p += p;
    if (t >= 4 && t <= 6) { p ^= 0xFFFFFFFFu << (2 * k); *neg = 1u << (2 * k); }
    return (t == 0 || t == 7) ? 0 : p;
}
static void ee_add3(u32 x, u32 y, u32 z, u32 *lo, u32 *hi)
{
    const u32 u = x ^ y;
    *lo = u ^ z;
    *hi = ((u & z) | (x & y)) << 1;
}
/* 24 x 24 mantissa product as the EE multiplier forms it */
static u64 ee_mul_mant(u32 a, u32 b)
{
    u32 d[8], n[8], l0, h0, l1, h1, l2, h2, l3, h3, l4, h4, l5, h5;
    for (int k = 0; k < 8; k++) d[k] = ee_booth(a, b, k, &n[k]);
    ee_add3(d[1], d[2], d[3], &l0, &h0);
    ee_add3(d[4] & ~0x7FFu, d[5] & ~0xFFFu, d[6], &l1, &h1);
    h1 |= n[6] | (d[5] & 0x800);
    d[7] |= (d[5] & 0x400) + n[5];
    ee_add3(d[0], l0, h0, &l2, &h2);
    ee_add3(d[7], l1, h1, &l3, &h3);
    ee_add3(h2, l3, h3, &l4, &h4);
    ee_add3(l2, l4, h4, &l5, &h5);
    h5 += n[7];
    const u32 sum = (l5 & 0xFFFF8000u) + (h5 & 0xFFFF8000u);
    const u64 full = (u64)a * b;
    return full - ((sum ^ (u32)full) & 0x8000);
}

uint32_t gt4s_fmul(uint32_t x, uint32_t y)
{
    const u32 ex = EXP(x), ey = EXP(y);
    const u32 sign = (x ^ y) & 0x80000000u;
    if (!ex || !ey) return sign;
    s32 e = (s32)(ex + ey) - 127;
    const u32 a = MANT(x), b = MANT(y);
    u64 p = (u64)a * b;
    /* the tree's correction takes 2^15 off at most: it reaches the kept bits (23 up) only through a
       borrow, when bits 15..22 are all clear */
    if (!(p & 0x7F8000u)) p = ee_mul_mant(a, b);
    u32 m = (u32)(p >> 23);
    if (m > 0xFFFFFFu) m >>= 1, e++;
    if (e > 255) return sign | 0x7FFFFFFFu;
    if (e < 1) return sign;
    return sign | ((u32)e << 23) | (m & 0x7FFFFFu);
}

/* SRT digit from the carry-save remainder: +1 at >= 1/4, -1 below -1/2, else 0 */
static int ee_sel(u32 sum, u32 carry)
{
    const s32 t = (s32)(((sum & ~0xFFFFFFu) + carry) | (sum & 0xFFFFFFu));
    return t >= (1 << 23) ? 1 : t < -(1 << 24) ? -1 : 0;
}

uint32_t gt4s_fdiv(uint32_t x, uint32_t y)
{
    const s32 ea = (s32)EXP(x), eb = (s32)EXP(y);
    const u32 sign = (x ^ y) & 0x80000000u;
    if (!ea) return eb ? sign : sign | 0x7FFFFFFFu;
    if (!eb) return sign | 0x7FFFFFFFu;
    const u32 bm = MANT(y) << 2;
    u32 cs = MANT(x) << 2, cc = 0, q = 0;
    int qb = 1;
    for (int i = 0; i < 25; i++) {
        q = (q << 1) + (u32)qb;
        const u32 add = qb > 0 ? ~bm : qb < 0 ? bm : 0;
        if (qb > 0) cc++;
        const u32 u = cs ^ cc, lo = u ^ add, hi = ((cs & cc) | (u & add)) << 1;
        qb = qb ? ee_sel(lo, hi) : ee_sel(cs, cc);
        cs = lo << 1;
        cc = hi << 1;
    }
    s32 e = ea - eb + 126;
    if (q >= (1u << 24)) e++, q >>= 1;
    if (e > 255) return sign | 0x7FFFFFFFu;
    if (e < 1) return sign;
    return sign | ((u32)e << 23) | (q & 0x7FFFFFu);
}

/* sqrt.s: the root of |x|, +0 for exponent 0 */
uint32_t gt4s_fsqrt(uint32_t x)
{
    x &= 0x7FFFFFFFu;
    if (!(x & 0x7F800000u)) return 0;
    u32 cs = MANT(x) << 1, cc = 0, q = 0;
    if (!(x & 0x800000u)) cs <<= 1;
    int qb = 1;
    for (int i = 0; i < 25; i++) {
        const u32 adjust = q + (u32)(qb * (1 << (24 - i)));
        q += (u32)(qb * (1 << (25 - i)));
        const u32 add = qb > 0 ? ~adjust : qb < 0 ? adjust : 0;
        if (qb > 0) cc++;
        const u32 u = cs ^ cc, lo = u ^ add, hi = ((cs & cc) | (u & add)) << 1;
        qb = qb ? ee_sel(lo, hi) : ee_sel(cs, cc);
        cs = lo << 1;
        cc = hi << 1;
    }
    const u32 e = (EXP(x) + 127) >> 1;
    return ((q >> 2) & 0x7FFFFFu) | (e << 23);
}

/* rsqrt.s fd, fs, ft: fs / sqrt(|ft|) */
uint32_t gt4s_frsqrt(uint32_t s, uint32_t t) { return gt4s_fdiv(s, gt4s_fsqrt(t)); }

/* cvt.s.w: exact below 2^24; above, the EE truncates */
uint32_t gt4s_cvtsw(int32_t v)
{
    if (!v) return 0;
    const u32 sign = v < 0 ? 0x80000000u : 0;
    u32 m = v < 0 ? (u32)-v : (u32)v;
    const int top = 31 - __builtin_clz(m);
    if (top > 23) m >>= top - 23;
    else m <<= 23 - top;
    return sign | ((u32)(127 + top) << 23) | (m & 0x7FFFFFu);
}

/* cvt.w.s: truncates; from 2^31 up it saturates by sign */
int32_t gt4s_cvtws(uint32_t a)
{
    if ((a & 0x7F800000u) > 0x4E800000u) return (a >> 31) ? (s32)0x80000000u : 0x7FFFFFFF;
    const s32 e = (s32)EXP(a) - 150;
    if (e < -23) return 0;
    const u32 m = MANT(a);
    const s32 v = e >= 0 ? (s32)(m << e) : (s32)(m >> -e);
    return (a >> 31) ? -v : v;
}
