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

DWORD WINAPI Helper(void*)
{
    BusyThread();
    gt4_fpe_thread_init();
    SetThreadDescription(GetCurrentThread(), L"gt4 cars");
    t_carHelper = true;
    for (;;)
    {
        uint32_t a = g_awake.load(std::memory_order_acquire);
        if (!(a & 1))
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
    int n = e ? atoi(e) - 1 : cores >= 12 ? 3 : cores >= 8 ? 2 : cores >= 6 ? 1 : 0;
    n = std::clamp(n, 0, 15);
    int made = 0;
    for (; made < n; made++)
    {
        HANDLE h = CreateGameThread(1u << 20, Helper, nullptr); // (game code: its stack below 2 GB)
        if (!h)
            break;
        CloseHandle(h);
    }
    if (made)
        Log("physics: the cars on %d threads", made + 1);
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
