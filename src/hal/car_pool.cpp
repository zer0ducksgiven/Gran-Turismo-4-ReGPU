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
    c = g_cars.fetch_add(1, std::memory_order_acq_rel);
    if (uint32_t(c) >= uint32_t(c >> 32))
        return false;
    const Job job = g_job;
    job.body(job.arg, int(uint32_t(c)));
    g_left.fetch_sub(1, std::memory_order_acq_rel);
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

// Which passes of func_0034DB30 run so: a bit each, by the number it gives them (0: the collisions only)
extern "C" unsigned GT4_GAME_ABI gt4_cars_passes(void)
{
    static const unsigned mask = getenv("GT4_PHYS_PASSES") ? unsigned(strtoul(getenv("GT4_PHYS_PASSES"), nullptr, 16)) : 0x1A5FFF8;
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
