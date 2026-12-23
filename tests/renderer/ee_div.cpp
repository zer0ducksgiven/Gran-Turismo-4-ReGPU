// Bit-exact verification of gt4_ee_div fast paths and slim SRT fallback against the
// 25-digit reference SRT loop across edge exponents, signs, power-of-2 divisors, equal
// mantissas, boundary mantissas, and randomized pairs.
#include <cassert>
#include <cstdint>
#include <cstdio>

extern "C" {
#define GT4_EE_SCRATCH
unsigned long long gt4_ee_mul_mant(unsigned, unsigned) { return 0; }
#include "game/runtime/ee_float.c"
}

namespace
{
uint32_t RefDiv(uint32_t x, uint32_t y)
{
    const int32_t ea = int32_t((x >> 23) & 0xFFu), eb = int32_t((y >> 23) & 0xFFu);
    const uint32_t sign = (x ^ y) & 0x80000000u;
    if (!ea || !eb)
        return !ea && eb ? sign : sign | 0x7FFFFFFFu;
    const uint32_t bm = ((y & 0x7FFFFFu) | 0x800000u) << 2;
    uint32_t cs = ((x & 0x7FFFFFu) | 0x800000u) << 2, cc = 0, q = 0, r = 0x800000u;
    auto est = [](uint32_t s, uint32_t c) { return ((s & 0xFF000000u) + c) | (s & 0x800000u); };
    for (int i = 0; i < 24; i++)
    {
        const uint32_t u = cs ^ cc, g = cs & cc, nN = u & bm;
        const uint32_t uN = u ^ bm, gN = g | nN;
        const uint32_t uP = uN ^ 0xFFFFFFFEu, gP = g | (u ^ nN) | 1u;
        const uint32_t tN = est(uN, gN * 2), tP = est(uP, gP * 2), tZ = est(cs, cc);
        const uint32_t l1 = r < 0x7F800000u ? uP : uN, g1 = r < 0x7F800000u ? gP : gN;
        const uint32_t t1 = r < 0x7F800000u ? tP : tN;
        const uint32_t lo = r < 0xFE800000u ? l1 : u, gg = r < 0xFE800000u ? g1 : g;
        const uint32_t t = r < 0xFE800000u ? t1 : tZ;
        q = 2 * (q + (r < 0x7F800000u)) - (r < 0xFE800000u);
        r = t - 0x800000u;
        cs = lo << 1;
        cc = gg << 2;
    }
    q = 2 * (q + (r < 0x7F800000u)) - (r < 0xFE800000u);
    int32_t e = ea - eb + 126;
    const uint32_t top = q >> 24;
    e += int32_t(top);
    q >>= top;
    if (e > 255)
        return sign | 0x7FFFFFFFu;
    if (e < 1)
        return sign;
    return sign | (uint32_t(e) << 23) | (q & 0x7FFFFFu);
}
}

int main()
{
    const uint32_t exps[] = { 0, 1, 2, 126, 127, 128, 254, 255 };
    const uint32_t mants[] = {
        0x000000u, 0x000001u, 0x000002u, 0x000003u, 0x2CFAACu, 0x3FFFFFu,
        0x400000u, 0x400001u, 0x555555u, 0x7FFFFDu, 0x7FFFFEu, 0x7FFFFFu
    };
    uint64_t checked = 0;
    for (uint32_t sa = 0; sa < 2; sa++)
        for (uint32_t sb = 0; sb < 2; sb++)
            for (uint32_t ea : exps)
                for (uint32_t eb : exps)
                    for (uint32_t ma : mants)
                        for (uint32_t mb : mants)
                        {
                            const uint32_t x = (sa << 31) | (ea << 23) | ma;
                            const uint32_t y = (sb << 31) | (eb << 23) | mb;
                            assert(gt4_ee_div(x, y) == RefDiv(x, y));
                            checked++;
                        }

    uint64_t s = 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < 200000; i++)
    {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        const uint64_t v = s * 0x2545F4914F6CDD1Dull;
        const uint32_t x = uint32_t(v);
        const uint32_t y = uint32_t(v >> 32);
        assert(gt4_ee_div(x, y) == RefDiv(x, y));
        checked++;
    }
    printf("ee_div: %llu pairs match bit-for-bit\n", (unsigned long long)checked);
    return 0;
}
