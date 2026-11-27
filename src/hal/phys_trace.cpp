// GT4_PHYS_TRACE=path: the race's car state after every simulation frame, for comparing runs and
// physics tick rates (tools/phys_trace.py reads it). Each record: "PHTR", the frame number, the car
// count, the bytes per car, then the conductor's 0x100 bytes at +0xF800 (race clock +0xF898, car
// count, order) and each car's entrant block from the dynamics conductor as it is in memory. GT4_PHYS_TRACE_FRAMES=n stops after n frames (default 7200, two minutes).
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "host/log.h"

namespace
{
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
            Log("phys trace: writing %s, %u frames", path, limit);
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
extern "C" void gt4_phys_trace(const void* conductor, unsigned frame)
{
    Trace& t = g_trace;
    if (!conductor || !t.Open() || t.frames >= t.limit)
        return;
    const uint8_t* c = (const uint8_t*)conductor;
    int32_t count;
    memcpy(&count, c + kCountOff, 4);
    if (count < 0 || count > 8)
        count = 0;
    const uint32_t head[4] = {0x52544850u /* PHTR */, frame, (uint32_t)count, kEntrantSize};
    const size_t at = t.buf.size();
    t.buf.resize(at + sizeof head + kClockSize + (size_t)count * kEntrantSize);
    memcpy(t.buf.data() + at, head, sizeof head);
    memcpy(t.buf.data() + at + sizeof head, c + kClockBase, kClockSize);
    memcpy(t.buf.data() + at + sizeof head + kClockSize, c + kEntrantBase, (size_t)count * kEntrantSize);
    if (++t.frames >= t.limit || t.buf.size() > (8u << 20))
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
extern "C" int gt4_phys_div_env(void)
{
    static int div = -1;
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
