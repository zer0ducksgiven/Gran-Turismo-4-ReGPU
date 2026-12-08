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

