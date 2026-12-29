// The VU1/VU0 translator's packed FMAC and OPMULA/OPMSUB code (tools/vu1_translate.py, the __m128
// forms in src/hal/vu1_rt.h) against the per-lane scalar form it replaced: the same register bits,
// MAC and status flags, on random registers weighted to the edge cases (exponent 0 and 255,
// overflow, underflow, signed zero), for every operand form and a spread of dest masks.
// Run: bash tests/hw/build_vu1_packed.sh
#include <atomic>
#include <iterator>
#include <thread>
#include <vector>
#include "hal/vu1_rt.h"
#include <cstdio>
using namespace hal;
static thread_local uint32_t rs = 12345;
static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static uint32_t rbits()
{
    uint32_t u = rnd();
    switch (rnd() % 8)
    {
    case 0: return u & 0x807FFFFF;              // zero exponent (denormal / zero)
    case 1: return u | 0x7F800000;              // exponent 255
    case 2: return (u & 0x80000000) | 0x7F7FFFFF;
    case 3: return (u & 0x807FFFFF) | (((rnd() % 4) + 125) << 23); // near 1
    case 4: return (u & 0x807FFFFF) | ((250 + rnd() % 5) << 23);   // overflow on mul
    case 5: return (u & 0x807FFFFF) | ((1 + rnd() % 3) << 23);     // underflow on mul
    default: return u;
    }
}
template <int D> int run(int op, int form)
{
    int bad = 0;
    for (int it = 0; it < 200000; it++)
    {
        Vu1 a{}, b{};
        for (int r = 1; r < 32; r++) for (int j = 0; j < 4; j++) a.vf[r].u[j] = rbits();
        for (int j = 0; j < 4; j++) a.acc.u[j] = rbits();
        a.i = VuBits(rbits()); a.q = VuBits(rbits());
        b = a;
        const int fs = 1 + rnd() % 31, ft = 1 + rnd() % 31, l = rnd() % 4, fd = 1 + rnd() % 31;
        const float qv = a.q;
        // scalar (the old emitted code)
        {
            Vu1& v = a; float ut[4] = {};
            for (int j = 0; j < 4; j++)
            {
                if (!(D & (8 >> j))) continue;
                const float x = VuIn(v.vf[fs].f[j]);
                const float y = form == 0 ? VuIn(v.vf[ft].f[j]) : form == 1 ? VuIn(v.vf[ft].f[l]) : form == 2 ? VuIn(v.i) : qv;
                ut[j] = op == 0 ? x + y : op == 1 ? x - y : op == 2 ? x * y : op == 3 ? VuIn(v.acc.f[j]) + x * y : VuIn(v.acc.f[j]) - x * y;
            }
            VuWriteD<true, true, D>(v, &v.vf[fd], fd, ut);
        }
        // packed (the new emitted code)
        {
            Vu1& v = b;
            const __m128 x = VuIn4(v.vf[fs]);
            const __m128 y = form == 0 ? VuIn4(v.vf[ft]) : form == 1 ? _mm_set1_ps(VuIn(v.vf[ft].f[l])) : form == 2 ? _mm_set1_ps(VuIn(v.i)) : _mm_set1_ps(qv);
            __m128 ut = op == 0 ? _mm_add_ps(x, y) : op == 1 ? _mm_sub_ps(x, y) : op == 2 ? _mm_mul_ps(x, y)
                      : op == 3 ? _mm_add_ps(VuIn4(v.acc), _mm_mul_ps(x, y)) : _mm_sub_ps(VuIn4(v.acc), _mm_mul_ps(x, y));
            VuWriteD<true, true, D>(v, &v.vf[fd], fd, ut);
        }
        if (memcmp(a.vf, b.vf, sizeof a.vf) || a.mac.Latest() != b.mac.Latest() || a.stat.Latest() != b.stat.Latest() || a.vfReady[fd] != b.vfReady[fd])
        {
            if (bad++ < 3)
                printf("D %d op %d form %d: reg %08X %08X %08X %08X vs %08X %08X %08X %08X mac %X vs %X\n", D, op, form,
                       a.vf[fd].u[0], a.vf[fd].u[1], a.vf[fd].u[2], a.vf[fd].u[3], b.vf[fd].u[0], b.vf[fd].u[1], b.vf[fd].u[2], b.vf[fd].u[3],
                       a.mac.Latest(), b.mac.Latest());
        }
    }
    return bad;
}
int opm()
{
    int bad = 0;
    for (int it = 0; it < 2000000; it++)
    {
        Vu1 a{}, b{};
        for (int r = 1; r < 32; r++) for (int j = 0; j < 4; j++) a.vf[r].u[j] = rbits();
        for (int j = 0; j < 4; j++) a.acc.u[j] = rbits();
        a.mac.Push(0, rnd() & 0xFF);
        b = a;
        const int fs = 1 + rnd() % 31, ft = 1 + rnd() % 31, fd = 1 + rnd() % 31, sub = it & 1;
        {
            Vu1& v = a; float ut[4] = {}; const Vf& s = v.vf[fs]; const Vf& t = v.vf[ft];
            if (sub) { ut[0] = VuIn(v.acc.f[0]) - VuIn(s.f[1]) * VuIn(t.f[2]); ut[1] = VuIn(v.acc.f[1]) - VuIn(s.f[2]) * VuIn(t.f[0]); ut[2] = VuIn(v.acc.f[2]) - VuIn(s.f[0]) * VuIn(t.f[1]); }
            else { ut[0] = VuIn(s.f[1]) * VuIn(t.f[2]); ut[1] = VuIn(s.f[2]) * VuIn(t.f[0]); ut[2] = VuIn(s.f[0]) * VuIn(t.f[1]); }
            VuWriteOpmT<true, true>(v, &v.vf[fd], fd, ut);
        }
        {
            Vu1& v = b;
            __m128 ut = sub ? _mm_sub_ps(VuIn4(v.acc), VuOpm(v.vf[fs], v.vf[ft])) : VuOpm(v.vf[fs], v.vf[ft]);
            VuWriteOpmT<true, true>(v, &v.vf[fd], fd, ut);
        }
        if (memcmp(a.vf, b.vf, sizeof a.vf) || a.mac.Latest() != b.mac.Latest() || a.stat.Latest() != b.stat.Latest())
            if (bad++ < 3) printf("opm sub %d: %08X %08X %08X vs %08X %08X %08X mac %X vs %X\n", sub, a.vf[fd].u[0], a.vf[fd].u[1], a.vf[fd].u[2], b.vf[fd].u[0], b.vf[fd].u[1], b.vf[fd].u[2], a.mac.Latest(), b.mac.Latest());
    }
    return bad;
}
template <int D> int all() { int n = 0; for (int op = 0; op < 5; op++) for (int f = 0; f < 4; f++) n += run<D>(op, f); return n; }
int main()
{
    // the build's MXCSR (no FTZ/DAZ change here, as in the game threads). A thread for each mask, with random numbers of its own.
    int (*const parts[])() = { opm, all<15>, all<8>, all<14>, all<1>, all<7>, all<5>, all<10>, all<12>, all<3> };
    std::atomic<int> n{ 0 };
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < std::size(parts); i++)
        threads.emplace_back([&n, part = parts[i], i] { rs ^= i * 0x9E3779B9u; n += part(); });
    for (std::thread& t : threads)
        t.join();
    printf("mismatches: %d\n", n.load());
    return n != 0;
}
