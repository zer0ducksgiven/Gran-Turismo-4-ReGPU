// GT4_PHYS_TRACE=path: the race's car state after every simulation frame, for comparing runs and
// physics tick rates (tools/phys_trace.py reads it). Each record: "PHTR", the frame number, the car
// count, the bytes per car, then the conductor's 0x100 bytes at +0xF800 (race clock +0xF898, car
// count, order) and each car's entrant block from the dynamics conductor as it is in memory. GT4_PHYS_TRACE_FRAMES=n stops after n frames (default 7200, two minutes).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "host/log.h"

namespace
{
constexpr size_t kBufSize = 9u << 20;
constexpr uint32_t kEntrantBase = 0x6698, kEntrantSize = 0x10A0, kCountOff = 0xF8A0, kClockBase = 0xF800, kClockSize = 0x100;

struct Trace
{
    HANDLE file = INVALID_HANDLE_VALUE;
    uint32_t frames = 0, limit = 7200;
    bool tried = false;
    std::vector<uint8_t> buf;

    bool Open()
    {
        if (tried)
            return file != INVALID_HANDLE_VALUE;
        tried = true;
        char path[MAX_PATH];
        DWORD n = GetEnvironmentVariableA("GT4_PHYS_TRACE", path, sizeof path);
        if (n == 0 || n >= sizeof path)
            return false;
        char num[32];
        DWORD m = GetEnvironmentVariableA("GT4_PHYS_TRACE_FRAMES", num, sizeof num);
        if (m > 0 && m < sizeof num)
            limit = (uint32_t)strtoul(num, nullptr, 10);
        file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            Log("phys trace: cannot create %s (%lu)", path, GetLastError());
        else
        {
            buf.reserve(kBufSize); // once: regrowing it in a 32-bit process can fail (bad_alloc)
            Log("phys trace: writing %s, %u frames", path, limit);
        }
        return file != INVALID_HANDLE_VALUE;
    }

    void Flush()
    {
        if (buf.empty())
            return;
        DWORD done = 0;
        WriteFile(file, buf.data(), (DWORD)buf.size(), &done, nullptr);
        buf.clear();
    }
};
Trace g_trace;
}

// The conductor is RaceBase+0x70 (func_0034DB30's self); frame is the port's simulation frame count.
extern "C" void gt4_watch_set(unsigned addr); // main.cpp

extern "C" void gt4_phys_trace(const void* conductor, unsigned frame)
{
    Trace& t = g_trace;
    // GT4_PHYS_WATCH=<hex offset in car 0>[@frame]: write-watch that field (needs GT4_WATCH_VPTR=0:0:0)
    static int watched = 0;
    if (!watched && conductor)
    {
        char w[32];
        DWORD n = GetEnvironmentVariableA("GT4_PHYS_WATCH", w, sizeof w);
        if (n == 0 || n >= sizeof w)
            watched = 1;
        else
        {
            const char* at = strchr(w, '@');
            if (!at || frame >= (unsigned)atoi(at + 1))
            {
                watched = 1;
                gt4_watch_set((unsigned)(uintptr_t)conductor + kEntrantBase + (unsigned)strtoul(w, nullptr, 16));
            }
        }
    }
    if (!conductor || !t.Open() || t.frames >= t.limit)
        return;
    // GT4_PHYS_KICK=<trace frame>: scale car 0's velocity by 1+1e-6 there (a chaos test: how far a
    // nudge that small carries the race, against how far n ticks do)
    static int kick = -2;
    if (kick == -2)
    {
        char w[16];
        DWORD n = GetEnvironmentVariableA("GT4_PHYS_KICK", w, sizeof w);
        kick = (n && n < sizeof w) ? atoi(w) : -1;
    }
    if (kick >= 0 && t.frames == (unsigned)kick)
    {
        float* v = (float*)((uint8_t*)conductor + kEntrantBase + 0x648);
        v[0] *= 1.000001f;
        v[1] *= 1.000001f;
        Log("phys kick: car 0 velocity at trace frame %d", kick);
    }
    const uint8_t* c = (const uint8_t*)conductor;
    int32_t count;
    memcpy(&count, c + kCountOff, 4);
    if (count < 0 || count > 8)
        count = 0;
    const uint32_t head[4] = {0x52544850u /* PHTR */, frame, (uint32_t)count, kEntrantSize};
    const size_t rec = sizeof head + kClockSize + (size_t)count * kEntrantSize;
    if (t.buf.size() + rec > kBufSize)
        t.Flush();
    const size_t at = t.buf.size();
    t.buf.resize(at + sizeof head + kClockSize + (size_t)count * kEntrantSize);
    memcpy(t.buf.data() + at, head, sizeof head);
    memcpy(t.buf.data() + at + sizeof head, c + kClockBase, kClockSize);
    memcpy(t.buf.data() + at + sizeof head + kClockSize, c + kEntrantBase, (size_t)count * kEntrantSize);
    if (++t.frames >= t.limit)
        t.Flush();
    if (t.frames == t.limit)
    {
        CloseHandle(t.file);
        t.file = INVALID_HANDLE_VALUE;
        Log("phys trace: done, %u frames", t.frames);
    }
}

// GT4_PHYS_DIV=n: the race's car physics in n ticks a 60 Hz frame (func_0034DB30); 6 is 360 Hz.
// Unset or 1: the PS2's one step a frame.
extern "C" int gt4_phys_probe_forced(void);
extern "C" int gt4_phys_div_env(void)
{
    static int div = -1;
    if (const int f = gt4_phys_probe_forced())
        return f;
    if (div < 0)
    {
        char num[16];
        DWORD n = GetEnvironmentVariableA("GT4_PHYS_DIV", num, sizeof num);
        div = n > 0 && n < sizeof num ? atoi(num) : 1;
        if (div < 1)
            div = 1;
        if (div > 16)
            div = 16;
        if (div > 1)
            Log("physics: %d ticks a frame (%d Hz)", div, div * 60);
    }
    return div;
}

// The physics step's cost on the game thread (RaceBase__updateRace around func_0034DB30), logged every
// 600 frames as "physics: step mean/max us" whenever GT4_PHYS_DIV or GT4_PHYS_TRACE is set.
extern "C" void gt4_phys_time(int end)
{
    static LARGE_INTEGER freq, start;
    static double sum = 0, peak = 0;
    static unsigned count = 0;
    static int on = -1;
    if (on < 0)
    {
        on = GetEnvironmentVariableA("GT4_PHYS_DIV", nullptr, 0) > 0 || GetEnvironmentVariableA("GT4_PHYS_TRACE", nullptr, 0) > 0;
        QueryPerformanceFrequency(&freq);
    }
    if (!on)
        return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!end)
    {
        start = now;
        return;
    }
    const double us = (double)(now.QuadPart - start.QuadPart) * 1e6 / (double)freq.QuadPart;
    sum += us;
    if (us > peak)
        peak = us;
    if (++count == 600)
    {
        Log("physics: step mean %.0f us, max %.0f us (%d ticks)", sum / count, peak, gt4_phys_div_env());
        sum = peak = 0;
        count = 0;
    }
}

// GT4_PHYS_PROBE=from,to,every (frames): on those frames the step runs twice from the same state,
// at GT4_PHYS_PROBE_DIV ticks (default 6) and at the race's own n (GT4_PHYS_DIV, default 1), and the conductor (cars included) is compared.
// For every float whose change over the frame is clear in both, the log of (change at n) /
// (change at 1) is summed per offset; at the last probe the offsets whose changes differ most
// (a ratio near n or 1/n is per-call logic not yet converted) go to gt4.log as "phys probe:".
// The race goes on from the second result. "at 1" below means at the race's own n.
namespace
{
constexpr uint32_t kConductorSize = 0x10140;
struct Probe
{
    int from = -1, to = -1, every = 1, div = 6;
    int forced = 0; // the div gt4_phys_div_env returns while probing (0: none)
    std::vector<uint8_t> before, atN;
    std::vector<double> logSum;
    std::vector<uint32_t> count, flips;
    double vAlong[8] = {}, vLat[8] = {}, vLatRef[8] = {};
    uint32_t vAlongN[8] = {}, vLatN[8] = {};
    unsigned probes = 0;
    bool parsed = false;
    void Parse()
    {
        if (parsed)
            return;
        parsed = true;
        char v[64];
        DWORD n = GetEnvironmentVariableA("GT4_PHYS_PROBE", v, sizeof v);
        if (n == 0 || n >= sizeof v)
            return;
        from = atoi(v);
        const char* c = strchr(v, ',');
        to = c ? atoi(c + 1) : from;
        c = c ? strchr(c + 1, ',') : nullptr;
        every = c ? atoi(c + 1) : 1;
        if (every < 1)
            every = 1;
        char d[16];
        n = GetEnvironmentVariableA("GT4_PHYS_PROBE_DIV", d, sizeof d);
        if (n > 0 && n < sizeof d)
            div = atoi(d);
        logSum.assign(kConductorSize / 4, 0.0);
        count.assign(kConductorSize / 4, 0);
        flips.assign(kConductorSize / 4, 0);
        Log("phys probe: frames %d..%d every %d, %d ticks against 1", from, to, every, div);
    }
};
Probe g_probe;
}

// 1 when this frame is probed: the state is kept and the next step runs at the probe's n
extern "C" int gt4_phys_probe_begin(const void* conductor, unsigned frame)
{
    Probe& p = g_probe;
    p.Parse();
    if (p.from < 0 || (int)frame < p.from || (int)frame > p.to || ((int)frame - p.from) % p.every)
        return 0;
    const uint8_t* c = (const uint8_t*)conductor;
    p.before.assign(c, c + kConductorSize);
    p.forced = p.div;
    return 1;
}

// after the probe's n-tick step: keep its result, put the state back, the next step runs at 1
extern "C" void gt4_phys_probe_mid(void* conductor)
{
    Probe& p = g_probe;
    uint8_t* c = (uint8_t*)conductor;
    p.atN.assign(c, c + kConductorSize);
    memcpy(c, p.before.data(), kConductorSize);
    p.forced = 0;
    p.forced = gt4_phys_div_env(); // the race's own n (GT4_PHYS_DIV): the race goes on from this step
}

extern "C" void gt4_phys_probe_end(const void* conductor, unsigned frame)
{
    Probe& p = g_probe;
    p.forced = 0;
    const uint8_t* one = (const uint8_t*)conductor;
    for (uint32_t w = 0; w < kConductorSize / 4; w++)
    {
        float s, a, b;
        memcpy(&s, p.before.data() + w * 4, 4);
        memcpy(&a, p.atN.data() + w * 4, 4);
        memcpy(&b, one + w * 4, 4);
        uint32_t bits;
        memcpy(&bits, &s, 4);
        if (bits >= 0x00100000u && bits < 0x02000000u) // a guest pointer, not a float
            continue;
        if (!(fabsf(s) < 1e7f && fabsf(a) < 1e7f && fabsf(b) < 1e7f))
            continue;
        const float da = a - s, db = b - s;
        const float scale = fabsf(s) * 1e-5f + 1e-6f;
        if (fabsf(da) < scale || fabsf(db) < scale)
            continue;
        if ((da > 0) != (db > 0))
        {
            p.flips[w]++;
            continue;
        }
        p.logSum[w] += log((double)fabsf(da) / (double)fabsf(db));
        p.count[w]++;
    }
    // each car's velocity change over the frame at n against at 1: along the velocity (drive and
    // drag) and across it, toward where the n = 1 step turned the car (cornering grip)
    for (int car = 0; car < 8; car++)
    {
        const uint32_t vo = 0x6698 + (uint32_t)car * 0x10A0 + 0x648;
        float v0[3], vn[3], v1[3];
        memcpy(v0, p.before.data() + vo, 12);
        memcpy(vn, p.atN.data() + vo, 12);
        memcpy(v1, one + vo, 12);
        const double sp = sqrt((double)v0[0] * v0[0] + (double)v0[1] * v0[1] + (double)v0[2] * v0[2]);
        if (!(sp > 10 && sp < 200))
            continue;
        double u[3], d1[3], dd[3], lat[3], l2 = 0, along1 = 0;
        for (int k = 0; k < 3; k++)
            u[k] = v0[k] / sp, d1[k] = (double)v1[k] - v0[k], dd[k] = (double)vn[k] - v1[k];
        for (int k = 0; k < 3; k++)
            along1 += d1[k] * u[k];
        for (int k = 0; k < 3; k++)
            lat[k] = d1[k] - along1 * u[k], l2 += lat[k] * lat[k];
        double ddAlong = 0, ddLat = 0;
        for (int k = 0; k < 3; k++)
            ddAlong += dd[k] * u[k];
        p.vAlong[car] += ddAlong;
        p.vAlongN[car]++;
        const double ln = sqrt(l2);
        if (ln * 60 < 3) // under 3 m/s/s of cornering
            continue;
        for (int k = 0; k < 3; k++)
            ddLat += dd[k] * lat[k] / ln;
        p.vLat[car] += ddLat;
        p.vLatRef[car] += ln;
        p.vLatN[car]++;
    }
    p.probes++;
    if ((int)frame + p.every > p.to)
    {
        for (int car = 0; car < 8; car++)
            if (p.vAlongN[car])
                Log("phys probe: car%d velocity change at n minus at 1: along %+.5f m/s/s (%u frames), across toward the turn %+.5f m/s/s "
                    "against %.3f m/s/s of cornering (%u frames)",
                    car, p.vAlong[car] * 60 / p.vAlongN[car], p.vAlongN[car], p.vLatN[car] ? p.vLat[car] * 60 / p.vLatN[car] : 0.0,
                    p.vLatN[car] ? p.vLatRef[car] * 60 / p.vLatN[car] : 0.0, p.vLatN[car]);
        struct Row { double mean; uint32_t w, n, flips; };
        std::vector<Row> rows;
        for (uint32_t w = 0; w < kConductorSize / 4; w++)
            if (p.count[w] >= p.probes / 4 + 1)
                rows.push_back({p.logSum[w] / p.count[w], w, p.count[w], p.flips[w]});
        std::sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) { return fabs(x.mean) > fabs(y.mean); });
        Log("phys probe: %u probes; offsets by mean change ratio (n/1), conductor-relative; cars at 0x6698 + i*0x10A0", p.probes);
        for (size_t i = 0; i < rows.size() && i < 120; i++)
        {
            const uint32_t off = rows[i].w * 4;
            const int car = off >= 0x6698 && off < 0x6698 + 8 * 0x10A0 ? (int)((off - 0x6698) / 0x10A0) : -1;
            const uint32_t rel = car >= 0 ? off - 0x6698 - (uint32_t)car * 0x10A0 : off;
            Log("phys probe: %s%d+%04X ratio %.3f (%u frames, %u sign flips)", car >= 0 ? "car" : "cond", car >= 0 ? car : 0,
                rel, exp(rows[i].mean), rows[i].n, rows[i].flips);
        }
    }
}

extern "C" int gt4_phys_probe_forced(void) { return g_probe.forced; }
