// GT4_LOOPLOG=file (test runs): the game's own picture loop (func_001016E8), a line a pass: how many VBLANKs it took and
// where its time went. The VBLANK clock closes a picture every 1/60 s whether the game drew one or not (the same one again),
// so the presenter's log (GT4_PRESENTLOG) shows nothing when the game stands still. GT4_STALL=ms as well: past that in one
// pass, the thread the game runs and the loop's own are looked at every millisecond, and the pass's line in gt4.log says
// what they were in (tools/looplog.py).
#include "hal/game_abi.h"
#include "hal/kernel.h"
#include "host/log.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace hal
{
void* RunningGameThread(int& id); // kernel.cpp
}
namespace
{
int64_t Now() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::atomic<int64_t> g_from{ 0 }; // this pass's start
std::mutex g_mutex;
std::map<std::string, int> g_seen; // a stalled pass's stacks, by thread
int g_samples = 0;
HANDLE g_loop = nullptr;

#if GT4_MACOS
void Look(HANDLE, const char*, std::string&) {} // (the Mac has `sample`: the pass's times alone there)
#else
// (the unwind data is all in the module's tables: nothing here takes a lock the stopped thread could hold,
// but for the loader's when the stack is in a DLL; those frames end the walk)
void Look(HANDLE h, const char* who, std::string& out)
{
    DWORD64 at[14];
    int n = 0;
    if (SuspendThread(h) == DWORD(-1))
        return;
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_FULL;
    static const DWORD64 self = DWORD64(uintptr_t(GetModuleHandleW(nullptr)));
    static const DWORD64 size = reinterpret_cast<const IMAGE_NT_HEADERS*>(uintptr_t(self + reinterpret_cast<const IMAGE_DOS_HEADER*>(uintptr_t(self))->e_lfanew))->OptionalHeader.SizeOfImage;
    if (GetThreadContext(h, &c))
    {
        // (stopped in a system call or a DLL: from the first of our own return addresses up the stack)
        const auto ours = [](DWORD64 a) { return a >= self && a < self + size; };
        if (!ours(c.Rip))
        {
            MEMORY_BASIC_INFORMATION m{};
            const DWORD64* sp = reinterpret_cast<const DWORD64*>(uintptr_t(c.Rsp));
            if (VirtualQuery(sp, &m, sizeof m) && m.State == MEM_COMMIT)
            {
                const DWORD64* top = reinterpret_cast<const DWORD64*>(uintptr_t(m.BaseAddress) + m.RegionSize);
                at[n++] = 0;
                for (int i = 0; i < 1500 && sp + i < top && n < 14; i++)
                    if (ours(sp[i]) && RtlLookupFunctionEntry(sp[i], &c.Rip, nullptr) && reinterpret_cast<const uint8_t*>(uintptr_t(sp[i]))[-5] == 0xE8)
                        at[n++] = sp[i];
            }
        }
        else
            for (; n < 14 && ours(c.Rip); )
            {
                at[n++] = c.Rip;
                DWORD64 base = 0;
                if (PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &base, nullptr))
                {
                    void* data = nullptr;
                    DWORD64 frame = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, fn, &c, &data, &frame, nullptr);
                }
                else
                    c.Rip = *reinterpret_cast<const DWORD64*>(uintptr_t(c.Rsp)), c.Rsp += 8;
            }
    }
    ResumeThread(h);
    out = who;
    char b[24];
    for (int i = 0; i < n; i++)
        snprintf(b, sizeof b, " %llx", (unsigned long long)at[i]), out += b;
}
#endif
DWORD WINAPI Sampler(void* p)
{
    const int64_t over = int64_t(atof(static_cast<const char*>(p)) * 1e6);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    for (;;)
    {
        Sleep(1);
        const int64_t from = g_from.load();
        if (!from || Now() - from < over)
            continue;
        int id = 0;
        const HANDLE h = hal::RunningGameThread(id);
        std::string a, b;
        char who[24];
        snprintf(who, sizeof who, "T%d", id);
        if (h)
            Look(h, who, a);
        if (h != g_loop)
            Look(g_loop, h ? "loop" : "idle:loop", b);
        std::lock_guard lock(g_mutex);
        if (g_from.load() != from)
            continue;
        g_samples++;
        if (!a.empty()) g_seen[a]++;
        if (!b.empty()) g_seen[b]++;
    }
}
}
// phase 0: a pass starts; 1: the update list ran; 2: the render list; 3: the picture is handed on (its VBLANK waited for)
extern "C" void GT4_GAME_ABI gt4_loop_mark(int phase)
{
    static FILE* const f = getenv("GT4_LOOPLOG") ? fopen(getenv("GT4_LOOPLOG"), "w") : nullptr;
    if (!f)
        return;
    static const int64_t t0 = Now();
    static int64_t at[4];
    static uint64_t vs = 0;
    static const char* const stall = getenv("GT4_STALL");
    const int64_t now = Now();
    if (phase == 0)
    {
        if (!at[0])
        {
            setvbuf(f, nullptr, _IOFBF, 1 << 16);
            fputs("ms,game,vblanks,update,draw,wait\n", f);
            if (stall)
            {
                DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_loop, 0, FALSE, DUPLICATE_SAME_ACCESS);
                CloseHandle(CreateThread(nullptr, 0, Sampler, const_cast<char*>(stall), 0, nullptr));
            }
        }
        else
        {
            const uint64_t v = hal::VsyncCount();
            const double u = double(at[1] - at[0]) * 1e-6, d = double(at[2] - at[1]) * 1e-6, w = double(at[3] - at[2]) * 1e-6;
            fprintf(f, "%.3f,%.2f,%llu,%.3f,%.3f,%.3f\n", double(at[0] - t0) * 1e-6, double(vs) / 59.94, (unsigned long long)(v - vs), u, d, w);
            static unsigned lines = 0;
            if (++lines % 256 == 0)
                fflush(f);
            std::lock_guard lock(g_mutex);
            if (v - vs > 1 && stall)
            {
                Log("stall: %llu VBLANKs at %.2f s: update %.1f ms, draw %.1f, wait %.1f; %d looks", (unsigned long long)(v - vs), double(vs) / 59.94, u, d, w, g_samples);
                std::vector<std::pair<int, std::string>> by;
                for (const auto& [s, n] : g_seen)
                    by.push_back({ n, s });
                std::sort(by.rbegin(), by.rend());
                for (size_t i = 0; i < by.size() && i < 12; i++)
                    Log("stall:   %3d %s", by[i].first, by[i].second.c_str());
            }
            g_seen.clear(), g_samples = 0;
        }
        vs = hal::VsyncCount();
        g_from = now;
    }
    at[phase & 3] = now;
}
