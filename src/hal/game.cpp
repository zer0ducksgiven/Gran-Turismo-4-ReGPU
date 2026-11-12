// Booting the native game code (gt4game.lib, from tools/port_link.py).
//
// 1. CORE.GT4's data section is placed at its PS2 address (guest RAM, hal/memory.h).
// 2. Code pointers in that data (vtables, callback and constructor tables) still hold PS2 code
//    addresses; each aligned word that equals a known PS2 function start is replaced by the native
//    function's address (gt4_functable). Native code lives at 0x60000000+, far from the PS2 range,
//    so a relocated word can never be mistaken for an unrelocated one.
// 3. The PS2 entry (0x00100008, hand-written start-up) is replaced by its call sequence
//    (gt4-decomp knowledge/architecture.md, section 1), run on a thread with a 16 MB stack.
#include "hal/iop.h"
#include "hal/game.h"
#include "hal/ipu.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>

#include "disc/core_gt4.h"
#include "disc/iso9660.h"
#include "hal/kernel.h"
#include "hal/memory.h"
#include "host/log.h"

#include <tlhelp32.h>

struct FuncEntry
{
    unsigned ps2;
    void (*native)(void);
};
extern "C" const FuncEntry gt4_functable[];
extern "C" const unsigned gt4_functable_count;

namespace
{
std::mutex g_stubMutex;
std::set<std::string> g_stubsSeen;
std::atomic<unsigned> g_stubCalls{ 0 };
}

// Called by every generated stub (a PS2 function with no native source yet).
static std::map<uint32_t, uint64_t> g_stubCounts;
extern "C" void gt4_unimplemented(unsigned address, const char* name)
{
    g_stubCalls++;
    bool first;
    {
        std::lock_guard lock(g_stubMutex);
        first = g_stubsSeen.insert(name).second;
        const uint64_t n = ++g_stubCounts[address];
        if (n == 100 || n == 1000 || n == 100000)
            Log("game: unimplemented PS2 function %s (0x%08X) called %llu times", name, address, (unsigned long long)n);
    }
    if (first)
        Log("game: unimplemented PS2 function %s (0x%08X), returning 0", name, address);
    if (getenv("GT4_STUB_FATAL"))
        Fatal("game: stopping at the first unimplemented function (GT4_STUB_FATAL)");
}

// GT4_RECOMP_TRACE=1: functions tools/gen_recomp.py recompiled log their first call, and the last
// 64 calls are kept for the crash report (gt4_recomp_dump), to find a native that misbehaves.
extern "C" int gt4_recomp_tracing = getenv("GT4_RECOMP_TRACE") != nullptr;
static const char* g_recompRing[64];
static std::atomic<unsigned> g_recompNext{ 0 };
extern "C" void gt4_watch_enter(const char* name); // main.cpp: GT4_WATCH
extern "C" void gt4_recomp_enter(const char* name)
{
    gt4_watch_enter(name);
    g_recompRing[g_recompNext++ & 63] = name;
    static std::mutex m;
    static std::set<const char*> seen;
    std::lock_guard lock(m);
    if (seen.insert(name).second)
        Log("recomp: first call %s", name);
}
extern "C" void gt4_recomp_dump()
{
    if (!gt4_recomp_tracing)
        return;
    const unsigned n = g_recompNext;
    for (unsigned i = n > 64 ? n - 64 : 0; i < n; i++)
        Log("recomp: call %u %s", i, g_recompRing[i & 63]);
}

// A call through a pointer from recompiled code that has float arguments loaded (a virtual call:
// `mov.s $f12, ...; jalr`). On the EE the floats travel in f12.. whatever the target's parameter
// order; natively they sit in declaration order among the integers, which only the target's
// signature gives. tools/gen_recomp.py writes the signatures it knows (gt4_fsig_table, sorted by
// PS2 address, "<return><parameters>" in i / f); the target's is looked up here by its native
// address and the arguments are laid out to match. cdecl: extra arguments are harmless.
struct FsigEntry
{
    unsigned ps2;
    const char* sig;
};
extern "C" const FsigEntry gt4_fsig_table[];
extern "C" const unsigned gt4_fsig_count;
extern "C" int gt4_fcall(unsigned target, const int* ia, const int* fa, int nf, int* f0)
{
    static std::once_flag once;
    static std::vector<std::pair<uintptr_t, unsigned>> byNative;
    std::call_once(once, [] {
        byNative.reserve(gt4_functable_count);
        for (unsigned i = 0; i < gt4_functable_count; i++)
            byNative.emplace_back(uintptr_t(gt4_functable[i].native), gt4_functable[i].ps2);
        std::sort(byNative.begin(), byNative.end());
    });
    unsigned ps2 = target;
    if (target < 0x00100000 || target >= 0x00617A14)
    {
        auto it = std::lower_bound(byNative.begin(), byNative.end(), std::make_pair(uintptr_t(target), 0u));
        ps2 = it != byNative.end() && it->first == target ? it->second : 0;
    }
    const FsigEntry* end = gt4_fsig_table + gt4_fsig_count;
    const FsigEntry* e = std::lower_bound(gt4_fsig_table, end, ps2, [](const FsigEntry& x, unsigned a) { return x.ps2 < a; });
    const char* sig = e != end && e->ps2 == ps2 && ps2 ? e->sig : nullptr;
    int argv[12] = {};
    int n = 0, ni = 0, nfl = 0;
    if (!sig && !(nf & 0xFF))
        ; // no floats loaded: nothing to place
    else if (sig)
        for (const char* c = sig + 1; *c && n < 12; c++)
            argv[n++] = *c == 'f' ? (nfl < 8 ? fa[nfl++] : 0) : (ni < 8 ? ia[ni++] : 0);
    else
    {
        static std::mutex m;
        static std::set<unsigned> seen;
        std::lock_guard lock(m);
        if (seen.insert(target).second)
            Log("game: call through a pointer with %d float argument(s) to 0x%08X (PS2 0x%08X): no float signature known, integers only", nf & 0xFF,
                target, ps2);
    }
    while (n < 12 && ni < 8)
        argv[n++] = ia[ni++];
    typedef int (*IntFn)(int, int, int, int, int, int, int, int, int, int, int, int);
    typedef float (*FloatFn)(int, int, int, int, int, int, int, int, int, int, int, int);
    // nf bit 8: the caller reads f0 after the call, so the target returns a float
    if ((sig && sig[0] == 'f') || (nf & 0x100))
    {
        const float r = reinterpret_cast<FloatFn>(uintptr_t(target))(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7],
                                                                      argv[8], argv[9], argv[10], argv[11]);
        memcpy(f0, &r, 4);
        return 0;
    }
    return reinterpret_cast<IntFn>(uintptr_t(target))(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9],
                                                      argv[10], argv[11]);
}

namespace hal
{
void* NativeFunction(uint32_t ps2Address)
{
    const FuncEntry* begin = gt4_functable;
    const FuncEntry* end = gt4_functable + gt4_functable_count;
    const FuncEntry* it = std::lower_bound(begin, end, ps2Address, [](const FuncEntry& e, uint32_t a) { return e.ps2 < a; });
    return it != end && it->ps2 == ps2Address ? reinterpret_cast<void*>(it->native) : nullptr;
}

uint32_t RelocateCodePointers(uint32_t first, uint32_t last)
{
    uint32_t count = 0;
    for (uint32_t a = first; a + 4 <= last; a += 4)
    {
        uint32_t* word = reinterpret_cast<uint32_t*>(Ptr(a));
        const uint32_t v = *word;
        if (v < 0x00100000 || v >= 0x00617A14 || (v & 3))
            continue;
        if (void* native = NativeFunction(v))
        {
            *word = uint32_t(uintptr_t(native));
            count++;
        }
    }
    return count;
}

bool LoadGame(const std::filesystem::path& disc)
{
    IsoImage iso;
    if (!iso.Open(disc))
        return false;
    auto core = iso.Find("CORE.GT4");
    if (!core)
    {
        Log("game: no CORE.GT4 on %s", disc.string().c_str());
        return false;
    }
    CoreImage image;
    std::string error;
    if (!UnpackCore(iso.ReadFile(*core), image, error))
    {
        Log("game: CORE.GT4: %s", error.c_str());
        return false;
    }
    uint32_t dataFirst = ~0u, dataLast = 0;
    for (const CoreSection& s : image.sections)
    {
        // Code below EE RAM is replaced by the native build. A section that runs into EE RAM
        // (the code section's tail: the .ctors/.dtors lists and constant pools) is placed from
        // there on.
        const uint32_t end = uint32_t(s.address + s.bytes.size());
        if (end <= kRamFirst)
            continue;
        const uint32_t from = std::max(s.address, kRamFirst);
        memcpy(Ptr(from), s.bytes.data() + (from - s.address), end - from);
        dataFirst = std::min(dataFirst, from);
        dataLast = std::max(dataLast, end);
    }
    const uint32_t relocated = RelocateCodePointers(dataFirst, dataLast);
    Log("game: data 0x%08X-0x%08X placed, %u code pointers relocated (%u native functions)", dataFirst, dataLast, relocated,
        gt4_functable_count);
    CdvdInit(disc.c_str());
    PadInit();
    PdiInit();
    McInit();
    IpuInit();
    return true;
}

namespace
{
using VoidFn = void (*)(void);

void Call(uint32_t ps2, const char* what)
{
    auto fn = reinterpret_cast<VoidFn>(NativeFunction(ps2));
    if (!fn)
        Fatal("game: start-up function 0x%08X (%s) has no native code", ps2, what);
    Log("game: -> %s (0x%08X)", what, ps2);
    fn();
    Log("game: <- %s", what);
}

DWORD WINAPI GameThread(void*)
{
    KernelInit();
    // The PS2 entry at 0x00100008, as a call sequence.
    Call(0x005B7560, "SDK initialiser");
    Call(0x005ADF20, "C runtime initialiser");
    Call(0x0048EF90, "library initialiser");
    Call(0x00107F08, "main");
    Call(0x005A3140, "exit");
    Log("game: main returned");
    return 0;
}

HANDLE g_thread = nullptr;
}

bool StartGame()
{
    g_thread = CreateThread(nullptr, 16u << 20, GameThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    return g_thread != nullptr;
}

bool GameRunning() { return g_thread && WaitForSingleObject(g_thread, 0) == WAIT_TIMEOUT; }
unsigned StubCalls() { return g_stubCalls; }
}

extern "C" void gt4_log_missing(unsigned ps2, const char* what)
{
    Log("game: %s at 0x%08X has no native code, skipped", what, ps2);
}

// The game's TTY (printf through DECI2 on the PS2): collected into lines for the log.
extern "C" void gt4_tty(const char* s, int len)
{
    static std::mutex m;
    static std::string line;
    std::lock_guard lock(m);
    for (int i = 0; i < len; i++)
    {
        if (s[i] == '\n')
        {
            Log("tty: %s", line.c_str());
            line.clear();
        }
        else if (s[i] != '\r')
            line += s[i];
    }
}

// Debug: a labelled 64-bit value in the log, from game code (no formatter there).
extern "C" void gt4_tty_hex(const char* what, unsigned long long v)
{
    Log("tty: %s %016llX", what, v);
}
