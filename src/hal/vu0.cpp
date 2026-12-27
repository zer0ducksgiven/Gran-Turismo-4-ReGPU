// VIF0: the DMA path into VU0 (channel 0). GT4 uploads VU0's micro programs (MPG) and data
// (UNPACK) through it; the programs are then run from the EE with vcallms (the recompiled code
// calls gt4_vu0_callms). VU0's micro and data memory are the mapped guest memory at 0x11000000
// (micro, 4 KB) and 0x11004000 (data, 4 KB), so direct EE accesses see the same bytes.
#include "hal/game_abi.h"
#include "hal/vu0.h"

#include <windows.h>

#include <atomic>
#include <bit>
#include <cmath>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "hal/dmac.h"
#include "hal/kernel.h"
#include "hal/memory.h"
#include "host/log.h"

namespace hal
{
namespace
{
constexpr uint32_t kVu0Micro = 0x11000000, kVu0Data = 0x11004000, kVu0Size = 0x1000;

struct Vif0Regs
{
    uint32_t cl = 1, wl = 1, mode = 0, mask = 0;
    uint32_t row[4] = {}, col[4] = {};
} g_v;

uint32_t PayloadWords(uint32_t code)
{
    const uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF;
    if (cmd == 0x20) return 1;
    if (cmd == 0x30 || cmd == 0x31) return 4;
    if (cmd == 0x4A) return (num ? num : 256) * 2;
    if (cmd >= 0x60)
    {
        const uint32_t vn = cmd >> 2 & 3, vl = cmd & 3, n = num ? num : 256;
        const uint32_t cl = g_v.cl, wl = g_v.wl ? g_v.wl : 1;
        const uint32_t data = wl <= cl ? n : (n / wl) * cl + (n % wl < cl ? n % wl : cl);
        const uint32_t bits = vn == 3 && vl == 3 ? 16 : (32u >> vl) * (vn + 1);
        return (data * bits + 31) / 32;
    }
    return 0;
}

// Only the straight forms GT4 is seen to use; anything else is logged once and skipped.
void Unpack(uint32_t code, const uint32_t* p)
{
    const uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF ? code >> 16 & 0xFF : 256;
    const uint32_t addr = (code & 0x3FF) * 16;
    const bool masked = cmd & 0x10;
    if ((cmd & 0xF) == 0xC && !masked && g_v.cl == g_v.wl && g_v.mode == 0) // V4-32, plain copy
    {
        for (uint32_t k = 0; k < num; k++)
            memcpy(Ptr(kVu0Data + ((addr + k * 16) & (kVu0Size - 1))), p + k * 4, 16);
        return;
    }
    static uint32_t warned = 0;
    if (warned != cmd)
    {
        warned = cmd;
        Log("vif0: UNPACK %02X (cl %u wl %u mode %u) not implemented", cmd, g_v.cl, g_v.wl, g_v.mode);
    }
}

#if GT4_SPECII
// Every UNPACK form (Spec II's own VU0 code sends V3-32 with STMASK write protection and more):
// mask, offset/difference modes, skipping and filling writes, as VIF1 does (vu1.cpp UnpackGeneric).
// VIF0 has no double buffer, so FLG adds nothing.
uint32_t Field0(const uint8_t* src, uint32_t vl, uint32_t idx, bool usn)
{
    switch (vl)
    {
    case 0: { uint32_t v; memcpy(&v, src + idx * 4, 4); return v; }
    case 1: { uint16_t v; memcpy(&v, src + idx * 2, 2); return usn ? v : uint32_t(int32_t(int16_t(v))); }
    default: { const uint8_t v = src[idx]; return usn ? v : uint32_t(int32_t(int8_t(v))); }
    }
}
void UnpackAny(uint32_t code, const uint32_t* payload)
{
    const uint32_t cmd = code >> 24 & 0x7F, num = (code >> 16 & 0xFF) ? (code >> 16 & 0xFF) : 256;
    const uint32_t vn = cmd >> 2 & 3, vl = cmd & 3;
    const bool masked = cmd & 0x10, usn = code & 0x4000;
    uint32_t addr = code & 0x3FF;
    const uint8_t* src = reinterpret_cast<const uint8_t*>(payload);
    const uint32_t bytesPer = vn == 3 && vl == 3 ? 2 : (4u >> vl) * (vn + 1);
    const uint32_t cl = g_v.cl, wl = g_v.wl ? g_v.wl : 1;
    uint32_t cycle = 0, consumed = 0;
    for (uint32_t n = 0; n < num; n++)
    {
        uint32_t v[4] = {};
        const bool fill = wl > cl && cycle >= cl;
        if (!fill)
        {
            const uint8_t* e = src + consumed++ * bytesPer;
            if (vn == 3 && vl == 3)
            {
                uint16_t c;
                memcpy(&c, e, 2);
                v[0] = (c & 0x1F) << 3; v[1] = (c >> 5 & 0x1F) << 3; v[2] = (c >> 10 & 0x1F) << 3; v[3] = (c >> 15 & 1) << 7;
            }
            else
            {
                for (uint32_t j = 0; j <= vn; j++)
                    v[j] = Field0(e, vl, j, usn);
                if (vn == 0) v[1] = v[2] = v[3] = v[0];
                else if (vn == 1) { v[2] = v[0]; v[3] = v[1]; }
                else if (vn == 2) v[3] = 0;
            }
        }
        uint32_t* dst = reinterpret_cast<uint32_t*>(Ptr(kVu0Data + (addr & 0xFF) * 16));
        const uint32_t row = cycle < 3 ? cycle : 3;
        for (uint32_t j = 0; j < 4; j++)
        {
            uint32_t m = masked ? (g_v.mask >> (row * 8 + j * 2) & 3) : 0;
            if (fill && m == 0)
                m = 1;
            switch (m)
            {
            case 0:
                if (g_v.mode == 1) dst[j] = v[j] + g_v.row[j];
                else if (g_v.mode == 2) dst[j] = g_v.row[j] = v[j] + g_v.row[j];
                else dst[j] = v[j];
                break;
            case 1: dst[j] = g_v.row[j]; break;
            case 2: dst[j] = g_v.col[row]; break;
            default: break;
            }
        }
        addr++;
        if (++cycle == wl)
        {
            if (cl > wl)
                addr += cl - wl;
            cycle = 0;
        }
    }
}

// A VIFcode with the i bit: VIF0 stops after it (STAT.VIS and INT, CODE = the VIFcode) and raises
// the VIF0 interrupt; it goes on when the game writes FBRST.STC (Vif0Resume). Spec II's VU0
// batches (0x0059A3A0) poll STAT for it, run a VU0 program over the data, then resume VIF0 for the
// next batch. Parsing stops there; the words after it wait in g_vif0Pend (dmac.cpp Ch0Service).
volatile uint32_t& Io0(uint32_t a) { return *reinterpret_cast<volatile uint32_t*>(hal::Ptr(a)); }
bool g_vif0Stalled = false;
unsigned g_vif0Stops = 0;
void Vif0Interrupt(uint32_t code)
{
    Io0(0x10003810u) = 0;   // FBRST
    Io0(0x10003880u) = code; // CODE
    Io0(0x10003800u) |= 0xC00u; // STAT: VIS, INT
    g_vif0Stalled = true;
    g_vif0Stops++; // (the caller raises the VIF0 interrupt once it has let go of channel 0)
}
#endif

void DumpMicro()
{
    // GT4_VU0_DUMP=path: write VU0 micro memory there after each upload (tools/vu1_translate.py
    // translates it ahead of time into src/hal/vu0_gen.cpp)
    const char* path = getenv("GT4_VU0_DUMP");
    if (!path)
        return;
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD n = 0;
    WriteFile(f, Ptr(kVu0Micro), kVu0Size, &n, nullptr);
    CloseHandle(f);
}
}

namespace
{
Vu1 g_vu0 = [] {
    Vu1 v;
    v.vf[0].f[3] = 1.0f; // vf0 = (0, 0, 0, 1)
    v.mem = Ptr(kVu0Data);
    return v;
}();
}

Vu1& Vu0() { return g_vu0; }

// The two programs GT4 weights a driver figure's points with, run once a point, tens of thousands of times a picture with a grid
// of open cars: 0x2E8 (from 0x308: its inputs already floats) a point and its normal, 0x460 (0x478) a point alone, each over four
// bones' matrices (vf8..vf23) by vf1's weights. The same operations in the same order as the translated ones (vu0_gen.cpp), kept in
// registers: the same bits. GT4_VU0_CHECK=1 runs both and tells where they differ
namespace
{
bool Vu0Weigh(Vu1& v, uint32_t pc)
{
    if (pc != 0x2E8 && pc != 0x308 && pc != 0x460 && pc != 0x478)
        return false;
    const bool normal = pc < 0x460, ints = pc == 0x2E8 || pc == 0x460;
    const auto ld = [&](int r) { return VuIn4(v.vf[r]); };
    const auto cvt = [&](int r) { return _mm_cvtepi32_ps(_mm_loadu_si128(reinterpret_cast<const __m128i*>(v.vf[r].i))); };
    const auto mul = [](__m128 a, __m128 b) { return VuF4(_mm_mul_ps(a, b)); };
    const auto mad = [](__m128 acc, __m128 a, __m128 b) { return VuF4(_mm_add_ps(acc, _mm_mul_ps(a, b))); };
#define GT4_LANE(r, n) _mm_shuffle_ps(r, r, _MM_SHUFFLE(n, n, n, n))
    __m128 v1, v2, v3 = _mm_setzero_ps(), v5, v6, v7, acc;
    if (ints)
    {
        v.i = VuBits(0x3C010204u);
        v1 = mul(cvt(1), _mm_set1_ps(VuIn(v.i)));
        v2 = VuF4(cvt(2));
        if (normal)
            v3 = VuF4(cvt(3));
    }
    else
    {
        v1 = ld(1), v2 = ld(2);
        if (normal)
            v3 = ld(3);
    }
    const __m128 w0 = GT4_LANE(v1, 0), w1 = GT4_LANE(v1, 1), w2 = GT4_LANE(v1, 2), w3 = GT4_LANE(v1, 3), v4 = ld(4), scale = GT4_LANE(v4, 0);
    const __m128 m8 = ld(8), m9 = ld(9), m10 = ld(10), m12 = ld(12), m13 = ld(13), m14 = ld(14), m16 = ld(16), m17 = ld(17), m18 = ld(18), m20 = ld(20), m21 = ld(21), m22 = ld(22);
    if (normal)
    {
        v5 = mul(v3, w0), v6 = mul(v3, w1), v7 = mul(v3, w2), v3 = mul(v3, w3);
        acc = mul(m8, GT4_LANE(v5, 0)), acc = mad(acc, m9, GT4_LANE(v5, 1)), acc = mad(acc, m10, GT4_LANE(v5, 2));
        acc = mad(acc, m12, GT4_LANE(v6, 0)), acc = mad(acc, m13, GT4_LANE(v6, 1)), acc = mad(acc, m14, GT4_LANE(v6, 2));
        acc = mad(acc, m16, GT4_LANE(v7, 0)), acc = mad(acc, m17, GT4_LANE(v7, 1)), acc = mad(acc, m18, GT4_LANE(v7, 2));
        acc = mad(acc, m20, GT4_LANE(v3, 0)), acc = mad(acc, m21, GT4_LANE(v3, 1)), v3 = mad(acc, m22, GT4_LANE(v3, 2));
        v2 = mul(v2, scale);
        v7 = mul(v3, v3);
        v7 = _mm_move_ss(v7, VuF4(_mm_add_ps(v7, GT4_LANE(v7, 1))));
        v7 = _mm_move_ss(v7, VuF4(_mm_add_ps(v7, GT4_LANE(v7, 2))));
        const float a = VuIn(v.vf[0].f[3]), b = std::sqrt(std::fabs(VuIn(_mm_cvtss_f32(v7))));
        v.q = v.qNew = VuF(b != 0.0f ? a / b : std::copysign(3.40282347e38f, a));
    }
    else
        v2 = mul(v2, scale), v7 = _mm_setzero_ps();
    // (a bone's share of the point: in the second program's own registers, which are left as each leaves them)
    const __m128 p0 = mul(v2, w0), p1 = mul(v2, w1), p2 = mul(v2, w2), p3 = mul(v2, w3);
    acc = mul(m8, GT4_LANE(p0, 0)), acc = mad(acc, m9, GT4_LANE(p0, 1)), acc = mad(acc, m10, GT4_LANE(p0, 2)), acc = mad(acc, ld(11), w0);
    acc = mad(acc, m12, GT4_LANE(p1, 0)), acc = mad(acc, m13, GT4_LANE(p1, 1)), acc = mad(acc, m14, GT4_LANE(p1, 2)), acc = mad(acc, ld(15), w1);
    acc = mad(acc, m16, GT4_LANE(p2, 0)), acc = mad(acc, m17, GT4_LANE(p2, 1)), acc = mad(acc, m18, GT4_LANE(p2, 2)), acc = mad(acc, ld(19), w2);
    acc = mad(acc, m20, GT4_LANE(p3, 0)), acc = mad(acc, m21, GT4_LANE(p3, 1)), acc = mad(acc, m22, GT4_LANE(p3, 2));
    const __m128 point = mad(acc, ld(23), w3);
    const auto st = [&](int r, __m128 x) { _mm_storeu_ps(v.vf[r].f, x); };
    if (ints)
        st(1, v1);
    st(2, point), _mm_storeu_ps(v.acc.f, acc);
    if (normal)
        st(3, mul(v3, _mm_set1_ps(v.q))), st(5, p1), st(6, p2), st(7, v7);
    else
        st(5, p0), st(6, p1), st(7, p2);
#undef GT4_LANE
    v.bk = -1;
    return true;
}
}

// A block of a driver figure's points (func_0049DA60's four unpackers, 0x0049D580, D728, DB08 and DCB0, which start the two
// programs above once a point): strips of {u16 or u8 count | more, the same unused, 4 bones} and that many points, written as the
// VIF1 transfer the models are drawn with at ctx+504. The same floats as Vu0Weigh's, the bones read once a strip. A figure
// whose bones are to the bit what they were (a far one between two solves: car_detail.c) has its block copied.
// GT4_WEIGH_CHECK=1: the game's own runs, and every byte is compared
namespace
{
const char* g_figure = nullptr; // the one being drawn (func_003B12E8)
struct WeighKey
{
    uint32_t figure, data, counts, scale, word, kind; // (word: ctx+64, a normals' block ends in it)
    auto operator<=>(const WeighKey&) const = default;
};
struct Weighed
{
    uint64_t bones[4] = {}; // the ones used
    std::vector<uint8_t> matrices, block;
    Vf vf[24], acc;
    float i = 0, q = 0;
    uint32_t head = 0; // the data's first 4 bytes
    uint64_t at = 0;
};
std::map<WeighKey, Weighed> g_weighed;
std::vector<uint8_t> g_weighScratch;
uint32_t g_weighAt = 0;

template <bool kNormal, bool kBytes> const uint8_t* WeighStrips(Vu1& v, const uint8_t* p, const uint8_t* palette, uint8_t* points, uint8_t* normals, uint64_t (&bones)[4])
{
    const auto mul = [](__m128 a, __m128 b) { return VuF4(_mm_mul_ps(a, b)); };
    const auto mad = [](__m128 acc, __m128 a, __m128 b) { return VuF4(_mm_add_ps(acc, _mm_mul_ps(a, b))); };
    const auto i4 = [](const uint8_t* at) { int x; memcpy(&x, at, 4); return _mm_cvtsi32_si128(x); };
    const auto out = [](uint8_t* to, __m128 x) { _mm_storel_pi(reinterpret_cast<__m64*>(to), x), _mm_store_ss(reinterpret_cast<float*>(to + 8), _mm_movehl_ps(x, x)); };
#define GT4_LANE(r, n) _mm_shuffle_ps(r, r, _MM_SHUFFLE(n, n, n, n))
    const __m128 scale = _mm_set1_ps(VuIn(v.vf[4].f[0])), third = _mm_set1_ps(VuIn(VuBits(0x3C010204u)));
    const float one = VuIn(v.vf[0].f[3]);
    for (bool more = true; more;)
    {
        uint32_t n;
        if (kBytes)
            n = p[0] & 0x7F, more = (p[0] & 0x80) != 0, p += 2;
        else
            n = (p[0] | p[1] << 8) & 0x7FFF, more = (p[1] & 0x80) != 0, p += 4;
        __m128 m[4][4];
        for (int b = 0; b < 4; b++)
        {
            const uint8_t* const from = palette + p[b] * 64;
            bones[p[b] >> 6] |= 1ull << (p[b] & 63);
            memcpy(&v.vf[8 + b * 4], from, 64);
            for (int c = 0; c < 4; c++)
                m[b][c] = VuIn4(v.vf[8 + b * 4 + c]);
        }
        p += 4;
        for (; n; n--)
        {
            __m128 weights, point, normal = _mm_setzero_ps();
            const uint8_t* const at = p;
            if (kBytes)
            {
                p += kNormal ? 13 : 10;
                weights = mul(_mm_cvtepi32_ps(_mm_cvtepi8_epi32(i4(p - 4))), third);
                point = VuF4(_mm_cvtepi32_ps(_mm_cvtepi16_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(at)))));
                if (kNormal)
                    normal = VuF4(_mm_cvtepi32_ps(_mm_cvtepi8_epi32(i4(at + 6))));
            }
            else
            {
                p += kNormal ? 40 : 28;
                weights = VuF4(_mm_loadu_ps(reinterpret_cast<const float*>(p - 16)));
                point = VuF4(_mm_loadu_ps(reinterpret_cast<const float*>(at)));
                if (kNormal)
                    normal = VuF4(_mm_loadu_ps(reinterpret_cast<const float*>(at + 12)));
            }
            const __m128 w[4] = { GT4_LANE(weights, 0), GT4_LANE(weights, 1), GT4_LANE(weights, 2), GT4_LANE(weights, 3) };
            __m128 acc;
            if (kNormal)
            {
                for (int b = 0; b < 4; b++)
                {
                    const __m128 part = mul(normal, w[b]);
                    acc = b ? mad(acc, m[b][0], GT4_LANE(part, 0)) : mul(m[b][0], GT4_LANE(part, 0));
                    acc = mad(acc, m[b][1], GT4_LANE(part, 1)), acc = mad(acc, m[b][2], GT4_LANE(part, 2));
                }
                const __m128 square = mul(acc, acc);
                __m128 sum = VuF4(_mm_add_ss(square, GT4_LANE(square, 1)));
                sum = VuF4(_mm_add_ss(sum, GT4_LANE(square, 2)));
                const float b = std::sqrt(std::fabs(VuIn(_mm_cvtss_f32(sum))));
                out(normals, mul(acc, _mm_set1_ps(VuF(b != 0.0f ? one / b : std::copysign(3.40282347e38f, one))))), normals += 12;
            }
            point = mul(point, scale);
            for (int b = 0; b < 4; b++)
            {
                const __m128 part = mul(point, w[b]);
                acc = b ? mad(acc, m[b][0], GT4_LANE(part, 0)) : mul(m[b][0], GT4_LANE(part, 0));
                acc = mad(acc, m[b][1], GT4_LANE(part, 1)), acc = mad(acc, m[b][2], GT4_LANE(part, 2)), acc = mad(acc, m[b][3], w[b]);
            }
            out(points, acc), points += 12;
        }
    }
#undef GT4_LANE
    return p;
}

// `to`: the block (at ctx+504, or the check's own); returns its bytes
uint32_t WeighBlock(Vu1& v, uint8_t* to, uint32_t word, const uint8_t* data, uint32_t points, uint32_t normals, bool bytes, const uint8_t* palette, uint64_t (&bones)[4])
{
    const auto put = [&](uint32_t at, uint32_t x) { memcpy(to + at, &x, 4); };
    uint32_t end = 12 + points * 12, second = 0;
    put(4, 0), put(8, points << 16 | 0x6800C000u);
    if (normals)
    {
        put(end, 0x20000000u), put(end + 4, 0xC0C0C0C0u), put(end + 8, points << 16 | normals | 0x7800C000u);
        second = end + 12, end = second + points * 12;
        put(end, 0x20000000u), put(end + 4, word), end += 8;
    }
    for (; end & 15; end += 4)
        put(end, 0);
    put(0, ((end >> 4) - 1) | 0x10000000u);
    if (normals)
        bytes ? WeighStrips<true, true>(v, data, palette, to + 12, to + second, bones) : WeighStrips<true, false>(v, data, palette, to + 12, to + second, bones);
    else
        bytes ? WeighStrips<false, true>(v, data, palette, to + 12, nullptr, bones) : WeighStrips<false, false>(v, data, palette, to + 12, nullptr, bones);
    return end;
}
}

void Vu0CallMs(uint32_t pc)
{
    Vu1& v = g_vu0;
    static const bool check = getenv("GT4_VU0_CHECK") != nullptr;
    if (!check && Vu0Weigh(v, pc & (kVu0Size - 1)))
        return;
    if (check && (pc == 0x2E8 || pc == 0x308 || pc == 0x460 || pc == 0x478))
    {
        const Vu1 before = v;
        Vu0Weigh(v, pc);
        const Vu1 fast = v;
        v = before;
        v.mem = Ptr(kVu0Data);
        VuRebase(v);
        Vu0Exec(v, pc);
        v.q = v.qNew;
        static uint64_t calls = 0, off = 0;
        const bool same = memcmp(v.vf, fast.vf, sizeof v.vf) == 0 && memcmp(&v.acc, &fast.acc, 16) == 0 && memcmp(&v.i, &fast.i, 4) == 0 && (pc >= 0x460 || memcmp(&v.q, &fast.q, 4) == 0);
        if (!same && off++ < 10)
            for (int r = 0; r < 32; r++)
                if (memcmp(&v.vf[r], &fast.vf[r], 16))
                    Log("vu0 check: %X vf%d %08X %08X %08X %08X not %08X %08X %08X %08X", pc, r, fast.vf[r].i[0], fast.vf[r].i[1], fast.vf[r].i[2], fast.vf[r].i[3], v.vf[r].i[0], v.vf[r].i[1], v.vf[r].i[2], v.vf[r].i[3]);
        if (++calls % 4000000 == 0)
            Log("vu0 check: %llu calls, %llu differ", (unsigned long long)calls, (unsigned long long)off);
        return;
    }
    v.mem = Ptr(kVu0Data);
    VuRebase(v);
    Vu0Exec(v, pc & (kVu0Size - 1));
    v.q = v.qNew; // the EE reads Q after the program: every divide has landed
    v.vf[0].f[0] = v.vf[0].f[1] = v.vf[0].f[2] = 0.0f;
    v.vf[0].f[3] = 1.0f;
}

#if GT4_SPECII
// A command's payload may come in a later transfer than its VIFcode (an MPG in a DMA tag's upper
// half, its code in the REF'd block): the words not yet parsed wait here.
std::vector<uint32_t> g_vif0Pend;
#endif

void Vif0Words(const uint32_t* in, uint32_t count)
{
#if GT4_SPECII
    static const bool g_vif0Log = getenv("GT4_VIF0_LOG") != nullptr;
    if (g_vif0Pend.size() > 65536)
    {
        Log("vif0: %u words waiting on one command: dropped", unsigned(g_vif0Pend.size()));
        g_vif0Pend.clear();
    }
    g_vif0Pend.insert(g_vif0Pend.end(), in, in + count);
    if (g_vif0Stalled)
        return;
    const uint32_t* w = g_vif0Pend.data();
    const uint32_t n = uint32_t(g_vif0Pend.size());
    uint32_t done = 0;
#else
    const uint32_t* w = in;
    const uint32_t n = count;
#endif
    for (uint32_t i = 0; i < n;)
    {
        const uint32_t code = w[i++];
        const uint32_t cmd = code >> 24 & 0x7F, imm = code & 0xFFFF;
        const uint32_t len = PayloadWords(code);
        if (i + len > n)
            break; // a command split across transfers (retail GT4 does not; Spec II: kept for the next)
        const uint32_t* p = w + i;
        switch (cmd)
        {
        case 0x00: case 0x07: case 0x10: case 0x11: case 0x13: break; // NOP, MARK, FLUSHE, FLUSH, FLUSHA
        case 0x01: g_v.cl = imm & 0xFF; g_v.wl = imm >> 8 & 0xFF; break;
        case 0x05: g_v.mode = imm & 3; break;
        case 0x14: case 0x15: Vu0CallMs(imm * 8); break; // MSCAL, MSCALF
        case 0x20: g_v.mask = p[0]; break;
        case 0x30: memcpy(g_v.row, p, 16); break;
        case 0x31: memcpy(g_v.col, p, 16); break;
        case 0x4A:
        {
            const uint32_t count = code >> 16 & 0xFF ? code >> 16 & 0xFF : 256;
            for (uint32_t k = 0; k < count; k++)
                memcpy(Ptr(kVu0Micro + ((imm + k) * 8 & (kVu0Size - 1))), p + k * 2, 8);
            Log("vif0: MPG %u pairs at %04X", count, imm * 8);
            DumpMicro();
            break;
        }
        default:
            if (cmd >= 0x60)
#if GT4_SPECII
                UnpackAny(code, p);
#else
                Unpack(code, p);
#endif
            else
            {
                static uint32_t warned = 0;
                if (warned != cmd)
                {
                    warned = cmd;
                    Log("vif0: command %02X not handled", cmd);
                }
            }
        }
        i += len;
#if GT4_SPECII
        done = i;
        if (g_vif0Log)
            Log("vif0: %08X (%u words)", code, len);
        if (code & 0x80000000u)
        {
            Vif0Interrupt(code);
            break;
        }
#endif
    }
#if GT4_SPECII
    g_vif0Pend.erase(g_vif0Pend.begin(), g_vif0Pend.begin() + done);
#endif
}

void Vif0Data(const uint8_t* data, uint32_t qwc) { Vif0Words(reinterpret_cast<const uint32_t*>(data), qwc * 4); }
}

#if GT4_SPECII
namespace hal
{
bool Vif0Stalled() { return g_vif0Stalled; }
bool Vif0Pending() { return !g_vif0Pend.empty(); }
unsigned Vif0Stops() { return g_vif0Stops; }
// FBRST.STC: clear the stall and parse on (to the next i bit, or the end of the words on hand)
void Vif0Resume()
{
    Io0(0x10003800u) &= ~0xC00u;
    Io0(0x10003810u) = 0;
    g_vif0Stalled = false;
    Vif0Words(nullptr, 0);
}
}
#endif

// The recompiled EE code (src/game/runtime/recomp_gen.c) reaches VU0 through these.
extern "C" hal::Vu1* gt4_vu0 = &hal::Vu0();
extern "C" void GT4_GAME_ABI gt4_vu0_callms(unsigned pc) { hal::Vu0CallMs(pc); }
// The figure whose models follow (0: none)
extern "C" void GT4_GAME_ABI gt4_weigh_figure(const char* figure) { hal::g_figure = figure; }
// 1: the block is written; 0: the game's own is to be run (and gt4_weigh_check called after)
extern "C" int GT4_GAME_ABI gt4_weigh(unsigned ctx, unsigned data, int points, int normals, const float* scale, int bytes)
{
    using namespace hal;
    static const int mode = getenv("GT4_WEIGH") ? atoi(getenv("GT4_WEIGH")) : 2; // (tests: 0 the game's own, 1 without the copies)
    static const bool check = getenv("GT4_WEIGH_CHECK") != nullptr;
    const auto at = [](uint32_t a) { return reinterpret_cast<uint8_t*>(uintptr_t(a)); };
    uint32_t to, word;
    uint32_t palette;
    memcpy(&to, at(ctx + 504), 4), memcpy(&word, at(ctx + 64), 4), memcpy(&palette, at(ctx + 3124), 4);
    g_weighAt = 0;
    if (!mode || !palette || (to & 15) || points <= 0)
        return 0;
    const uint8_t* const bonesNow = at(palette);
    Vu1& v = g_vu0;
    const Vu1* before = nullptr;
    static Vu1 kept;
    if (check)
        kept = v, before = &kept;
    v.vf[4].f[0] = *scale;
    v.vf[4].i[1] = bytes ? v.vf[4].i[0] >> 31 : 0, v.vf[4].i[2] = v.vf[4].i[3] = 0;
    uint8_t* out = at(to);
    if (check)
        g_weighScratch.resize(size_t(points) * 24 + 64), out = g_weighScratch.data();
    uint32_t size = 0, scaleBits, head;
    memcpy(&scaleBits, scale, 4), memcpy(&head, at(data), 4);
    Weighed* w = nullptr;
    const uint64_t now = GetTickCount64();
    if (mode > 1 && g_figure)
    {
        static uint64_t swept = 0;
        if (now - swept > 1000)
            std::erase_if(g_weighed, [now](const auto& e) { return now - e.second.at > 1000; }), swept = now;
        w = &g_weighed[{ uint32_t(uintptr_t(g_figure)), data, uint32_t(points) << 16 | uint32_t(normals & 0xFFFF), scaleBits, normals ? word : 0u, uint32_t(bytes) }];
        bool same = !w->block.empty() && w->head == head;
        const uint8_t* m = w->matrices.data();
        for (int k = 0; k < 4 && same; k++)
            for (uint64_t b = w->bones[k]; b && same; b &= b - 1, m += 64)
                same = memcmp(m, bonesNow + (k * 64 + std::countr_zero(b)) * 64, 64) == 0;
        if (same)
        {
            memcpy(out, w->block.data(), size = uint32_t(w->block.size()));
            memcpy(&v.vf[1], &w->vf[1], sizeof(Vf) * 23), v.acc = w->acc, v.i = w->i, v.q = v.qNew = w->q, v.bk = -1;
        }
        w->at = now;
    }
    if (!size)
    {
        uint64_t bones[4] = {};
        size = WeighBlock(v, out, word, at(data), uint32_t(points), uint32_t(normals), bytes != 0, bonesNow, bones);
        v.bk = -1;
        if (w)
        {
            w->matrices.clear();
            for (int k = 0; k < 4; k++)
                for (uint64_t b = w->bones[k] = bones[k]; b; b &= b - 1)
                {
                    const uint8_t* const m = bonesNow + (k * 64 + std::countr_zero(b)) * 64;
                    w->matrices.insert(w->matrices.end(), m, m + 64);
                }
            w->block.assign(out, out + size), w->head = head;
            memcpy(&w->vf[1], &v.vf[1], sizeof(Vf) * 23), w->acc = v.acc, w->i = v.i, w->q = v.q;
        }
    }
    if (check)
    {
        v = *before, g_weighAt = to, g_weighScratch.resize(size);
        return 0;
    }
    const uint32_t end = to + size;
    memcpy(at(ctx + 504), &end, 4);
    return 1;
}
extern "C" void GT4_GAME_ABI gt4_weigh_check(unsigned ctx)
{
    using namespace hal;
    if (!g_weighAt)
        return;
    static uint64_t blocks = 0, off = 0;
    uint32_t end;
    memcpy(&end, reinterpret_cast<void*>(uintptr_t(ctx + 504)), 4);
    const uint8_t* const is = reinterpret_cast<uint8_t*>(uintptr_t(g_weighAt));
    if ((end - g_weighAt != g_weighScratch.size() || memcmp(is, g_weighScratch.data(), g_weighScratch.size())) && off++ < 10)
    {
        size_t k = 0;
        while (k < g_weighScratch.size() && is[k] == g_weighScratch[k])
            k++;
        Log("weigh check: %u bytes, not %zu; first apart at %zu", end - g_weighAt, g_weighScratch.size(), k);
    }
    if (++blocks % 20000 == 0)
        Log("weigh check: %llu blocks, %llu differ, %zu kept", (unsigned long long)blocks, (unsigned long long)off, g_weighed.size());
}

// The C side (src/game/runtime/gt4_vu0.h, tools/gen_recomp.py header) reads hal::Vu1 through struct
// gt4_vu0_regs { vf[32][4]; acc[4]; vi[16]; q, qnew, i }: the offsets must match.
#include <cstddef>
static_assert(sizeof(hal::Vf) == 16, "gt4_vu0_regs vf row is 4 floats");
static_assert(offsetof(hal::Vu1, vf) == 0, "gt4_vu0_regs.vf");
static_assert(offsetof(hal::Vu1, acc) == 512, "gt4_vu0_regs.acc");
static_assert(offsetof(hal::Vu1, vi) == 528, "gt4_vu0_regs.vi");
static_assert(offsetof(hal::Vu1, q) == 560, "gt4_vu0_regs.q");
static_assert(offsetof(hal::Vu1, qNew) == 564, "gt4_vu0_regs.qnew");
static_assert(offsetof(hal::Vu1, i) == 568, "gt4_vu0_regs.i");
