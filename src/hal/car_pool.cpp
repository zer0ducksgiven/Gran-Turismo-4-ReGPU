// The race's physics on several cores.
//
// With 32 cars a race's 60 Hz step took the game's thread 5 to 9 ms, and no picture can start while it runs: at 400 pictures
// a second that was a gap of 5 ms every 60th of a second. The step is some twenty passes, each over every car, and in most of
// them a car reads and writes only what is its own (func_0034DB30 says which, and func_0045BB60 for the collisions). Those run
// here: the game's thread and a few helpers take the cars one by one, and the pass ends when the last car is done. Nothing
// is computed differently or in another order within a car, so the race is the same to the last bit (GT4_PHYS_TRACE).
//
// GT4_PHYS_THREADS=n: the game's thread and n - 1 helpers (1: no helpers, as before; default by the processor's cores).
#include "gs.h"
#include "kernel.h"
#include "game_abi.h"
#include "low_memory.h"
#include "memory.h"
#include "../host/log.h"
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <emmintrin.h>
#include <string>
#include <thread>

extern "C" void gt4_fpe_thread_init();
extern "C" void GT4_GAME_ABI gt4_irq_take(void);
extern "C" volatile unsigned gt4_irq_gfx;

namespace hal
{
thread_local bool t_carHelper = false; // (kernel.cpp gt4_irq_take: the graphics interrupts are the game thread's)

namespace
{
using CarBody = void(GT4_GAME_ABI*)(void* arg, int i);
struct Job
{
    CarBody body = nullptr;
    void* arg = nullptr;
};
// The cars left of the pass: the next one in the low half, the end in the high half. A helper late from the pass before may
// take one of these: that is a car like any other (the pass can't end without it, and `job` is written before this).
alignas(64) std::atomic<uint64_t> g_cars{ 0 };
alignas(64) std::atomic<int> g_left{ 0 };
alignas(64) std::atomic<uint32_t> g_awake{ 0 }; // odd: a step is running, the helpers look for cars without sleeping
Job g_job;
int g_helpers = -1;
int g_few = 0;                   // so many of them for an ordinary field, the rest for a big one only (kCrowd cars and more)
constexpr int kCrowd = 96;
int g_field = 0;                 // the cars of the step before
std::atomic<int> g_use{ 0 };     // how many work this step

bool TakeCar()
{
    uint64_t c = g_cars.load(std::memory_order_acquire);
    if (uint32_t(c) >= uint32_t(c >> 32))
        return false;
    // (a big field a few at a time: most passes are short, and the threads would mostly wait for this one number)
    const uint32_t end = uint32_t(c >> 32), few = end >= 96 ? 4 : end >= 48 ? 2 : 1;
    c = g_cars.fetch_add(few, std::memory_order_acq_rel);
    const uint32_t from = uint32_t(c), to = std::min(from + few, uint32_t(c >> 32));
    if (from >= to)
        return false;
    const Job job = g_job;
    for (uint32_t i = from; i < to; i++)
        job.body(job.arg, int(i));
    g_left.fetch_sub(int(to - from), std::memory_order_acq_rel);
    return true;
}

DWORD WINAPI Helper(void* which)
{
    const int id = int(reinterpret_cast<intptr_t>(which));
    BusyThread();
    gt4_fpe_thread_init();
    SetThreadDescription(GetCurrentThread(), L"gt4 cars");
    t_carHelper = true;
    for (;;)
    {
        uint32_t a = g_awake.load(std::memory_order_acquire);
        if (!(a & 1) || id >= g_use.load(std::memory_order_relaxed))
        {
#if GT4_MACOS
            g_awake.wait(a, std::memory_order_acquire);
#else
            WaitOnAddress(&g_awake, &a, sizeof a, INFINITE);
#endif
            continue;
        }
        if (!TakeCar())
            _mm_pause();
    }
}

int Helpers()
{
    if (g_helpers >= 0)
        return g_helpers;
    const char* e = getenv("GT4_PHYS_THREADS");
    const int cores = int(std::thread::hardware_concurrency());
    // (the pictures' own threads keep five to seven cores busy meanwhile)
    // Past 96 cars it is the cars that hold the pictures up, so they get two more.
    int n = e ? atoi(e) - 1 : cores >= 12 ? 3 : cores >= 8 ? 2 : cores >= 6 ? 1 : 0;
    g_few = n = std::clamp(n, 0, 15);
    if (!e && cores >= 8)
        n += 2;
    int made = 0;
    for (; made < n; made++)
    {
        HANDLE h = CreateGameThread(1u << 20, Helper, reinterpret_cast<void*>(intptr_t(made))); // (game code: its stack below 2 GB)
        if (!h)
            break;
        CloseHandle(h);
    }
    if (made)
        Log("physics: the cars on %d threads, big fields on %d", std::min(made, g_few) + 1, made + 1);
    return g_helpers = made;
}
}
}

// A step starts (1) and ends (0): the helpers are awake in between
extern "C" void GT4_GAME_ABI gt4_cars_awake(int on)
{
    using namespace hal;
    if (!Helpers() || (g_awake.load(std::memory_order_relaxed) & 1) == uint32_t(on != 0))
        return;
    if (on)
        g_use.store(g_field >= kCrowd ? g_helpers : std::min(g_few, g_helpers), std::memory_order_relaxed), g_field = 0;
    g_awake.fetch_add(1, std::memory_order_acq_rel);
    if (on)
#if GT4_MACOS
        g_awake.notify_all();
#else
        WakeByAddressAll(&g_awake);
#endif
}

// Which passes of func_0034DB30 run so: a bit each, by the number it gives them (0: the collisions only); 25 to 27: func_003F4638,
// func_00365E80 and func_004146E8, over the pairs of cars
extern "C" unsigned GT4_GAME_ABI gt4_cars_passes(void)
{
    static const unsigned mask = getenv("GT4_PHYS_PASSES") ? unsigned(strtoul(getenv("GT4_PHYS_PASSES"), nullptr, 16)) : 0xFA5FFFC;
    return mask;
}

// body(arg, i) for the cars first to n - 1, on whichever threads are free; back when all are done
extern "C" void GT4_GAME_ABI gt4_cars_run(int first, int n, void (GT4_GAME_ABI* body)(void*, int), void* arg)
{
    using namespace hal;
    const CarBody f = body;
    static const bool backwards = getenv("GT4_PHYS_ORDER") && atoi(getenv("GT4_PHYS_ORDER")) == 1; // (tests: no car may depend on another's turn)
    if (backwards)
    {
        for (int i = n - 1; i >= first; i--)
            f(arg, i);
        return;
    }
    if (n - first < 4 || !(g_awake.load(std::memory_order_relaxed) & 1) || t_carHelper)
    {
        for (int i = first; i < n; i++)
            f(arg, i);
        return;
    }
    g_field = std::max(g_field, n);
    g_job = { f, arg };
    g_left.store(n - first, std::memory_order_relaxed);
    g_cars.store(uint64_t(uint32_t(n)) << 32 | uint32_t(first), std::memory_order_release);
    while (TakeCar())
        ;
    while (g_left.load(std::memory_order_acquire) > 0)
    {
        if (gt4_irq_gfx)
            gt4_irq_take();
        _mm_pause();
    }
}

// The first car from i on that the point `at` may be within `limit` of (n: none): not past any of its five planes (func_003E3C48,
// the course's movable objects against every car; its own test follows for the cars given)
extern "C" int GT4_GAME_ABI gt4_planes_skip(const float* planes, const float* at, float limit, int i, int n)
{
    limit += 0.05f + std::fabs(limit) * 0.01f;
    const auto past = [&](const float* p) { return p[0] * at[0] + p[1] * at[1] + p[2] * at[2] + p[3] > limit; };
    for (const float* p = planes + i * 20; i < n; i++, p += 20)
        if (!past(p) && !past(p + 4) && !past(p + 8) && !past(p + 12) && !past(p + 16))
            return i;
    return n;
}

// The next car from j on that car i's collision item may touch (n: none), for the two tests over every pair of cars: with 32
// cars 12,000 pairs a frame, nearly all of them far apart. The game's own test follows for each car returned; this one only
// leaves out what is clearly beyond its limits (host floats, with room for the EE's rounding). items: the items' addresses,
// reach: car i's row of the squared reaches. swept: func_0045ECB0's boxes over the tick instead of func_0045FAD0's centres.
extern "C" int GT4_GAME_ABI gt4_item_near(const uint32_t* items, const float* reach, int i, int j, int n, int swept)
{
    const auto at = [](uint32_t p, uint32_t off) { return *reinterpret_cast<const float*>(hal::Ptr(p + off)); };
    const uint32_t me = items[i];
    if (!*reinterpret_cast<const int*>(hal::Ptr(me + 0x430)))
        return n;
    const float z = at(me, 0x398);
    if (swept)
    {
        const float lx = at(me, 0x3D4), ly = at(me, 0x3D8), sx = at(me, 0x3E4), sy = at(me, 0x3E8);
        for (; j < n; j++)
        {
            const uint32_t o = items[j];
            if (j == i || !*reinterpret_cast<const int*>(hal::Ptr(o + 0x430)) || std::fabs(at(o, 0x398) - z) > 4.1f)
                continue;
            const float dx = at(o, 0x3DC) - lx, dy = at(o, 0x3E0) - ly;
            if (dx < -0.1f || dy < -0.1f || at(o, 0x3E4) + sx < dx - 0.1f || at(o, 0x3E8) + sy < dy - 0.1f)
                continue;
            return j;
        }
        return n;
    }
    const float x = at(me, 0x390), y = at(me, 0x394);
    for (; j < n; j++)
    {
        const uint32_t o = items[j];
        if (j == i || !*reinterpret_cast<const int*>(hal::Ptr(o + 0x430)) || std::fabs(at(o, 0x398) - z) > 4.1f)
            continue;
        const float dx = at(o, 0x390) - x, dy = at(o, 0x394) - y;
        if (dx * dx + dy * dy > reach[j] * 1.02f + 0.5f)
            continue;
        return j;
    }
    return n;
}

// The same for all of a car's others at once, from a copy of where they are that the game's thread takes before the pass:
// 128 cars are 16,000 pairs a test, six ticks a step. What gt4_near_mask leaves out gt4_item_near would too.
namespace
{
constexpr int kNear = 128; // (GT4_GRID_MAX)
struct NearCars
{
    int n = 0, swept = 0;
    alignas(16) uint32_t alive[kNear];
    alignas(16) float z[kNear], a[6][kNear]; // (centres: x y; swept: low x y, high x y, size x y)
} g_near;
}

extern "C" void GT4_GAME_ABI gt4_near_take(const uint32_t* items, int n, int swept)
{
    static const uint32_t kSwept[6] = { 0x3D4, 0x3D8, 0x3DC, 0x3E0, 0x3E4, 0x3E8 }, kCentre[2] = { 0x390, 0x394 };
    g_near.n = n = std::clamp(n, 0, kNear), g_near.swept = swept;
    for (int j = 0; j < n; j++)
    {
        const uint8_t* const o = reinterpret_cast<const uint8_t*>(hal::Ptr(items[j]));
        g_near.alive[j] = *reinterpret_cast<const int*>(o + 0x430) ? ~0u : 0;
        g_near.z[j] = *reinterpret_cast<const float*>(o + 0x398);
        for (int k = 0; k < (swept ? 6 : 2); k++)
            g_near.a[k][j] = *reinterpret_cast<const float*>(o + (swept ? kSwept[k] : kCentre[k]));
    }
    for (int j = n; j < kNear && (j & 3); j++)
        g_near.alive[j] = 0;
}

// Item j was pushed somewhere else since (centres only: func_0045CBB8 moves it on the level)
extern "C" void GT4_GAME_ABI gt4_near_moved(const uint32_t* items, int j)
{
    const uint8_t* const o = reinterpret_cast<const uint8_t*>(hal::Ptr(items[j]));
    g_near.a[0][j] = *reinterpret_cast<const float*>(o + 0x390), g_near.a[1][j] = *reinterpret_cast<const float*>(o + 0x394);
}

extern "C" void GT4_GAME_ABI gt4_near_mask(const float* reach, int i, unsigned long long* out, int words)
{
    const NearCars& c = g_near;
    for (int w = 0; w < words; w++)
        out[w] = 0;
    if (!c.alive[i])
        return;
    const auto all = [](float f) { return _mm_set1_ps(f); };
    const __m128 z = all(c.z[i]), off = all(4.1f), unsign = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    for (int j = 0; j < c.n; j += 4)
    {
        // ("not beyond", as there: a number that is none leaves the pair in)
        __m128 in = _mm_and_ps(_mm_load_ps(reinterpret_cast<const float*>(c.alive + j)), _mm_cmpngt_ps(_mm_and_ps(_mm_sub_ps(_mm_load_ps(c.z + j), z), unsign), off));
        if (c.swept)
        {
            const __m128 edge = all(-0.1f);
            const __m128 dx = _mm_sub_ps(_mm_load_ps(c.a[2] + j), all(c.a[0][i])), dy = _mm_sub_ps(_mm_load_ps(c.a[3] + j), all(c.a[1][i]));
            in = _mm_and_ps(in, _mm_and_ps(_mm_cmpnlt_ps(dx, edge), _mm_cmpnlt_ps(dy, edge)));
            in = _mm_and_ps(in, _mm_cmpnlt_ps(_mm_add_ps(_mm_load_ps(c.a[4] + j), all(c.a[4][i])), _mm_add_ps(dx, edge)));
            in = _mm_and_ps(in, _mm_cmpnlt_ps(_mm_add_ps(_mm_load_ps(c.a[5] + j), all(c.a[5][i])), _mm_add_ps(dy, edge)));
        }
        else
        {
            const __m128 dx = _mm_sub_ps(_mm_load_ps(c.a[0] + j), all(c.a[0][i])), dy = _mm_sub_ps(_mm_load_ps(c.a[1] + j), all(c.a[1][i]));
            const __m128 far2 = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(reach + j), all(1.02f)), all(0.5f));
            in = _mm_and_ps(in, _mm_cmpngt_ps(_mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy)), far2));
        }
        if (const unsigned long long m = unsigned(_mm_movemask_ps(in)); m && j / 64 < words)
            out[j / 64] |= m << (j & 63);
    }
    if (i / 64 < words)
        out[i / 64] &= ~(1ull << (i & 63));
}

// Quick looks in host floats before the EE's own arithmetic, for tests whose answer is nearly always no: each says no only
// where that is certain, by a margin far above what the two kinds of float can differ by; everything else, and any number that
// is none, is left to the exact code. So nothing that they answer can change a race.
namespace
{
constexpr float kFar = 8000.0f; // past this a place's last bit is worth more than the margins below allow for

// A car's outline as gt4_item_sweep turns it, now ([0]) and at the step's end ([1]), about its own centre
struct alignas(16) Outline
{
    float x[2][8], y[2][8];   // its corners
    float nx[2][8], ny[2][8]; // its sides' normals, with k: how far a point is inside
    float tx[2][8], ty[2][8]; // along its sides, a unit long
    float k[8], from[8], to[8]; // where on that a side starts and ends
};
Outline g_outline[kNear];
bool g_outlined[kNear];

inline float Num(const uint8_t* o, uint32_t at) { return *reinterpret_cast<const float*>(o + at); }
}

// GT4_SIFT_CHECK=1: what a quick look below turned down goes through the exact code all the same, which reports here what it
// found (wrong 1: it should not have been turned down)
extern "C" int GT4_GAME_ABI gt4_sift_check(void)
{
    static const bool on = getenv("GT4_SIFT_CHECK") != nullptr;
    return on;
}
extern "C" void GT4_GAME_ABI gt4_sift_told(int which, int wrong)
{
    static std::atomic<unsigned> told[4], bad[4];
    const unsigned n = ++told[which & 3], b = wrong ? ++bad[which & 3] : bad[which & 3].load();
    if (wrong ? b <= 50 : n % 1000000 == 0)
        Log("sift: %s: %u turned down, %u of them wrongly", which == 0 ? "sweeps" : which == 1 ? "overlaps" : which == 2 ? "triangles" : "boxes in the picture", n, b);
}

// Item i's outline, once its place at the step's end is known (func_0045C5A8). Its own data only: any thread
extern "C" void GT4_GAME_ABI gt4_sift_outline(const void* item, int i)
{
    if (unsigned(i) >= unsigned(kNear))
        return;
    const uint8_t* const o = static_cast<const uint8_t*>(item);
    Outline& c = g_outline[i];
    g_outlined[i] = false;
    for (int w = 0; w < 2; w++)
    {
        const float a = Num(o, w ? 0x3B0 : 0x39C);
        if (!(std::fabs(a) < 200.0f) || !(std::fabs(Num(o, w ? 0x3A4 : 0x390)) < kFar) || !(std::fabs(Num(o, w ? 0x3A8 : 0x394)) < kFar))
            return;
        const float s = std::sin(a), k = std::cos(a);
        for (int e = 0; e < 8; e++)
        {
            const uint32_t at = 0x228 + e * 0x2C;
            const float x0 = Num(o, at), y0 = Num(o, at + 4), dx = Num(o, at + 8) - x0, dy = Num(o, at + 12) - y0;
            const float nx = Num(o, at + 16), ny = Num(o, at + 20), len = std::sqrt(dx * dx + dy * dy);
            if (!(std::fabs(x0) < 50.0f) || !(std::fabs(y0) < 50.0f) || !(len > 0.001f) || !(len < 50.0f) || !(std::fabs(nx * nx + ny * ny - 1.0f) < 0.01f))
                return;
            // (the look below takes the side's two ends to be on its line)
            const float k0 = x0 * nx + y0 * ny + Num(o, at + 24), k1 = (x0 + dx) * nx + (y0 + dy) * ny + Num(o, at + 24);
            if (!(std::fabs(k0) < 0.002f) || !(std::fabs(k1) < 0.002f))
                return;
            const float ux = dx / len, uy = dy / len;
            c.x[w][e] = k * x0 - s * y0, c.y[w][e] = s * x0 + k * y0;
            c.nx[w][e] = k * nx - s * ny, c.ny[w][e] = s * nx + k * ny;
            c.tx[w][e] = k * ux - s * uy, c.ty[w][e] = s * ux + k * uy;
            c.k[e] = Num(o, at + 24);
            c.from[e] = x0 * ux + y0 * uy, c.to[e] = c.from[e] + len;
        }
    }
    g_outlined[i] = true;
}

// 0: no corner of item j comes in over a side of item i this step (gt4_item_sweep), for certain. A corner does so where it is
// inside that side's line at the start and outside at the end, and where its way crosses the line between the side's own ends;
// one that slides along the line (within 5 mm of it all the while) is not told by the ends.
extern "C" int GT4_GAME_ABI gt4_sift_sweep(const void* self, const void* other, int i, int j)
{
    if (unsigned(i) >= unsigned(kNear) || unsigned(j) >= unsigned(kNear) || !g_outlined[i] || !g_outlined[j])
        return 1;
    const uint8_t* const p = static_cast<const uint8_t*>(self);
    const uint8_t* const q = static_cast<const uint8_t*>(other);
    const Outline &a = g_outline[i], &b = g_outline[j];
    const float ax = Num(q, 0x390) - Num(p, 0x390), ay = Num(q, 0x394) - Num(p, 0x394);
    const float bx = Num(q, 0x3A4) - Num(p, 0x3A4), by = Num(q, 0x3A8) - Num(p, 0x3A8);
    const auto all = [](float f) { return _mm_set1_ps(f); };
    const __m128 slack = all(0.0025f), less = all(-0.0025f), slide = all(0.005f), unsign = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    for (int v = 0; v < 8; v++)
    {
        const float px = ax + b.x[0][v], py = ay + b.y[0][v], qx = bx + b.x[1][v], qy = by + b.y[1][v];
        if (!(std::fabs(qx - px) + std::fabs(qy - py) < 2.0f))
            return 1;
        const __m128 PX = all(px), PY = all(py), QX = all(qx), QY = all(qy);
        for (int e = 0; e < 8; e += 4)
        {
            const __m128 k = _mm_load_ps(a.k + e);
            const __m128 start = _mm_add_ps(_mm_add_ps(_mm_mul_ps(PX, _mm_load_ps(a.nx[0] + e)), _mm_mul_ps(PY, _mm_load_ps(a.ny[0] + e))), k);
            const __m128 end = _mm_add_ps(_mm_add_ps(_mm_mul_ps(QX, _mm_load_ps(a.nx[1] + e)), _mm_mul_ps(QY, _mm_load_ps(a.ny[1] + e))), k);
            __m128 no = _mm_or_ps(_mm_cmplt_ps(start, less), _mm_cmpgt_ps(end, slack));
            // (as the side sees it, both at the start and at the end: it may turn)
            const __m128 at0 = _mm_add_ps(_mm_mul_ps(PX, _mm_load_ps(a.tx[0] + e)), _mm_mul_ps(PY, _mm_load_ps(a.ty[0] + e)));
            const __m128 at1 = _mm_add_ps(_mm_mul_ps(QX, _mm_load_ps(a.tx[1] + e)), _mm_mul_ps(QY, _mm_load_ps(a.ty[1] + e)));
            const __m128 beside = _mm_or_ps(_mm_cmplt_ps(_mm_max_ps(at0, at1), _mm_sub_ps(_mm_load_ps(a.from + e), all(0.05f))),
                                            _mm_cmpgt_ps(_mm_min_ps(at0, at1), _mm_add_ps(_mm_load_ps(a.to + e), all(0.05f))));
            const __m128 moves = _mm_or_ps(_mm_cmpgt_ps(_mm_and_ps(start, unsign), slide), _mm_cmpgt_ps(_mm_and_ps(end, unsign), slide));
            no = _mm_or_ps(no, _mm_and_ps(beside, moves));
            if (_mm_movemask_ps(no) != 15)
                return 1;
        }
    }
    return 0;
}

// The other item's corners that may be inside this one's outline as they stand (func_0045FAD0's overlap), a bit each: one left
// out is outside for certain
extern "C" int GT4_GAME_ABI gt4_sift_overlap(const void* self, const void* other)
{
    const uint8_t* const p = static_cast<const uint8_t*>(self);
    const uint8_t* const q = static_cast<const uint8_t*>(other);
    const float cx = Num(p, 0x390), cy = Num(p, 0x394);
    if (!(std::fabs(cx) < kFar) || !(std::fabs(cy) < kFar))
        return 0xFF;
    // (corner e's place at 0x18 + e * 0x44; the side that ends at it starts at the one before)
    alignas(16) float x[12], y[12];
    for (int e = 0; e < 8; e++)
        x[e + 1] = Num(p, 0x18 + e * 0x44) - cx, y[e + 1] = Num(p, 0x1C + e * 0x44) - cy;
    x[0] = x[8], y[0] = y[8];
    __m128 X[2], Y[2], EX[2], EY[2];
    for (int h = 0; h < 2; h++)
    {
        X[h] = _mm_load_ps(x + h * 4), Y[h] = _mm_load_ps(y + h * 4);
        EX[h] = _mm_sub_ps(_mm_loadu_ps(x + h * 4 + 1), X[h]), EY[h] = _mm_sub_ps(_mm_loadu_ps(y + h * 4 + 1), Y[h]);
        const __m128 unsign = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF)), most = _mm_set1_ps(20.0f);
        if (_mm_movemask_ps(_mm_and_ps(_mm_cmplt_ps(_mm_and_ps(X[h], unsign), most), _mm_cmplt_ps(_mm_and_ps(Y[h], unsign), most))) != 15)
            return 0xFF;
    }
    int may = 0;
    for (int v = 0; v < 8; v++)
    {
        const float px = Num(q, 0x18 + v * 0x44) - cx, py = Num(q, 0x1C + v * 0x44) - cy;
        if (!(std::fabs(px) < 40.0f) || !(std::fabs(py) < 40.0f))
        {
            may |= 1 << v;
            continue;
        }
        const __m128 PX = _mm_set1_ps(px), PY = _mm_set1_ps(py), off = _mm_set1_ps(-0.1f);
        int out = 0;
        for (int h = 0; h < 2 && !out; h++)
            out = _mm_movemask_ps(_mm_cmplt_ps(_mm_sub_ps(_mm_mul_ps(EX[h], _mm_sub_ps(PY, Y[h])), _mm_mul_ps(EY[h], _mm_sub_ps(PX, X[h]))), off));
        if (!out)
            may |= 1 << v;
    }
    return may;
}

// The triangles of a course section that the line from start along way may meet, in their order, into out (GT4Course's
// RunwayData::checkHit): a triangle is left out where one of that function's three side tests turns it down for certain. way
// is the caller's own (EE) difference. The margin: a place's last bits, on either side, times what they are multiplied by.
extern "C" int GT4_GAME_ABI gt4_sift_course(const float* start, const float* way, const void* vertices, const void* triangles, const unsigned short* indices, int n,
                                            unsigned short* out)
{
    const uint8_t* const vs = static_cast<const uint8_t*>(vertices);
    const uint8_t* const ts = static_cast<const uint8_t*>(triangles);
    const auto all = [](float f) { return _mm_set1_ps(f); };
    const __m128 SX = all(start[0]), SY = all(start[1]), SZ = all(start[2]), DX = all(way[0]), DY = all(way[1]), DZ = all(way[2]);
    const __m128 unsign = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF)), none = _mm_setzero_ps();
    const float reach = std::fabs(start[0]) + std::fabs(start[1]) + std::fabs(start[2]), len = std::fabs(way[0]) + std::fabs(way[1]) + std::fabs(way[2]);
    const __m128 place = all(len * reach * 1e-6f), size = all(len * 4e-6f);
    int found = 0;
    for (int at = 0; at < n; at += 4)
    {
        const int m = std::min(4, n - at);
        __m128 v[3][3], sum[3];
        const uint16_t* tri[4];
        for (int l = 0; l < 4; l++)
            tri[l] = reinterpret_cast<const uint16_t*>(ts + size_t(indices[at + (l < m ? l : 0)]) * 12);
        for (int c = 0; c < 3; c++)
        {
            __m128 r[4];
            for (int l = 0; l < 4; l++)
                r[l] = _mm_loadu_ps(reinterpret_cast<const float*>(vs + size_t(tri[l][c]) * 16));
            _MM_TRANSPOSE4_PS(r[0], r[1], r[2], r[3]);
            v[c][0] = _mm_sub_ps(r[0], SX), v[c][1] = _mm_sub_ps(r[1], SY), v[c][2] = _mm_sub_ps(r[2], SZ);
            sum[c] = _mm_add_ps(_mm_add_ps(_mm_and_ps(v[c][0], unsign), _mm_and_ps(v[c][1], unsign)), _mm_and_ps(v[c][2], unsign));
        }
        // way . (p x q)
        const auto turn = [&](const __m128* p, const __m128* q) {
            const __m128 x = _mm_sub_ps(_mm_mul_ps(p[1], q[2]), _mm_mul_ps(p[2], q[1]));
            const __m128 y = _mm_sub_ps(_mm_mul_ps(p[2], q[0]), _mm_mul_ps(p[0], q[2]));
            const __m128 z = _mm_sub_ps(_mm_mul_ps(p[0], q[1]), _mm_mul_ps(p[1], q[0]));
            return _mm_add_ps(_mm_add_ps(_mm_mul_ps(DX, x), _mm_mul_ps(DY, y)), _mm_mul_ps(DZ, z));
        };
        const auto margin = [&](__m128 p, __m128 q) { return _mm_add_ps(_mm_mul_ps(place, _mm_add_ps(p, q)), _mm_mul_ps(size, _mm_mul_ps(p, q))); };
        // (b . (way x a) is way . (a x b))
        const __m128 sa = turn(v[0], v[1]), sb = turn(v[0], v[2]), sc = turn(v[1], v[2]);
        __m128 no = _mm_cmpgt_ps(sa, margin(sum[0], sum[1]));
        no = _mm_or_ps(no, _mm_cmplt_ps(sb, _mm_sub_ps(none, margin(sum[0], sum[2]))));
        no = _mm_or_ps(no, _mm_cmpgt_ps(sc, margin(sum[1], sum[2])));
        const int gone = _mm_movemask_ps(no);
        for (int l = 0; l < m; l++)
            if (!(gone >> l & 1))
                out[found++] = indices[at + l];
    }
    return found;
}

// Which of n points may be the nearest to (x, y, z), in order, into out (at least n long): those whose distance is within 5 cm
// of the least (host floats: the caller settles it with the EE's). ids: the caller's own number is left out; out[j]: so is j.
extern "C" int GT4_GAME_ABI gt4_nearest_of(const float* at, const unsigned char* ids, const unsigned char* left_out, int n, int me, const float* from, unsigned char* out)
{
    float d2[kNear], least = 1e30f;
    n = std::clamp(n, 0, kNear);
    const float *px = at, *py = at + kNear, *pz = at + 2 * kNear; // (GT4_GRID_MAX apart)
    for (int j = 0; j < n; j++)
    {
        const float dx = px[j] - from[0], dy = py[j] - from[1], dz = pz[j] - from[2], d = dx * dx + dy * dy + dz * dz;
        // (a number that is none, or too large: the caller looks at all of them)
        if (!(d < 1e12f) && ids[j] != me && !left_out[j])
            return -1;
        d2[j] = ids[j] == me || left_out[j] ? 1e30f : d;
        least = std::min(least, d2[j]);
    }
    if (least >= 1e29f)
        return 0;
    const float r = std::sqrt(least) + 0.05f, most = r * r * 1.0001f;
    int found = 0;
    for (int j = 0; j < n; j++)
        if (d2[j] <= most)
            out[found++] = static_cast<unsigned char>(j);
    return found;
}

// GT4_STEP_TIMES=1: where a race step's time on the game's thread goes, a line every 600 steps. Each mark has the time since the
// one before: 0 to 31 the passes of func_0034DB30 by number, from 40 on as named here (47 ends a step).
extern "C" int GT4_GAME_ABI gt4_step_times(void)
{
    static const bool on = getenv("GT4_STEP_TIMES") != nullptr;
    return on;
}
extern "C" void GT4_GAME_ABI gt4_step_mark(int id)
{
    static uint64_t last = 0, spent[64], steps = 0, first = 0;
    static LARGE_INTEGER began;
    if (hal::t_carHelper)
        return;
    const uint64_t now = __rdtsc();
    if (last)
        spent[id & 63] += now - last;
    else
        first = now, QueryPerformanceCounter(&began);
    last = now;
    if (id != 47 || ++steps % 600)
        return;
    LARGE_INTEGER t, hz;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&hz);
    const double us = double(t.QuadPart - began.QuadPart) * 1e6 / double(hz.QuadPart) / double(now - first) / 600.0;
    static const char* const names[] = { "outside", "rest", "collisions", "car pairs", "order", "gap table", "gaps", "overtaking" };
    std::string line;
    char one[64];
    int order[64];
    for (int i = 0; i < 64; i++)
        order[i] = i;
    std::sort(order, order + 64, [&](int a, int b) { return spent[a] > spent[b]; });
    for (const int i : order)
        if (double(spent[i]) * us >= 5)
        {
            if (i >= 40 && i <= 47)
                snprintf(one, sizeof one, " %s %.0f", names[i - 40], double(spent[i]) * us);
            else
                snprintf(one, sizeof one, " p%d %.0f", i, double(spent[i]) * us);
            line += one;
        }
    Log("step times (us a step):%s", line.c_str());
    for (uint64_t& s : spent)
        s = 0;
    first = last = __rdtsc(), QueryPerformanceCounter(&began);
}
