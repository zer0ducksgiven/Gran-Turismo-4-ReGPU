#include <cstring>
#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include "host/log.h"

#if !GT4_MACOS // the Mac's: src/platform/macos/guest_memory.cpp
namespace hal
{
#if GT4_X64
namespace
{
constexpr uintptr_t kTop = 0x80000000u;
constexpr size_t kHeapSize = 64u << 20; // reserved; committed as it fills
constexpr uintptr_t kGrain = 0x10000;    // what Windows hands out addresses by
constexpr uintptr_t kPiece = 16u << 20;  // held in pieces of this at most: a thread's stack takes one or two apart

HANDLE LowHeap()
{
    static const HANDLE heap = [] {
        MEM_ADDRESS_REQUIREMENTS where = { nullptr, reinterpret_cast<void*>(kTop - 1), 0 };
        MEM_EXTENDED_PARAMETER p = {};
        p.Type = MemExtendedParameterAddressRequirements;
        p.Pointer = &where;
        // (both looked up: VirtualAlloc2 is not in kernel32's import library, RtlCreateHeap in none we link)
        using Alloc2 = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
        using Create = PVOID(NTAPI*)(ULONG, PVOID, SIZE_T, SIZE_T, PVOID, PVOID);
        const auto alloc = reinterpret_cast<Alloc2>(GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "VirtualAlloc2"));
        const auto create = reinterpret_cast<Create>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlCreateHeap"));
        // Wine (Linux): RtlCreateHeap on a block of the caller's takes all of it as committed and writes its header
        // straight in (a crash at the block's start + 0x10 as the game starts), where Windows commits it as it fills:
        // committed up front there (untouched pages cost nothing)
        const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        const bool wine = ntdll && GetProcAddress(ntdll, "wine_get_version");
        void* base = alloc ? alloc(GetCurrentProcess(), nullptr, kHeapSize, MEM_RESERVE | (wine ? MEM_COMMIT : 0), PAGE_READWRITE, &p, 1) : nullptr;
        const HANDLE h = base && create ? create(0, base, kHeapSize, 0, nullptr, nullptr) : nullptr;
        if (!h)
            Log("low memory: no heap below 2 GB (block %p, error %lu)", base, GetLastError());
        return h;
    }();
    return heap;
}

// What is free below 2 GB, held so that only the game gets it (HoldLowMemory): address -> size
std::mutex g_heldLock;
std::map<uintptr_t, size_t> g_held;
bool g_holding = false;

// (g_heldLock held)
void HoldFree(uintptr_t from, uintptr_t to)
{
    MEMORY_BASIC_INFORMATION mbi{};
    for (uintptr_t a = from; a < to && VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi));)
    {
        const uintptr_t next = uintptr_t(mbi.BaseAddress) + mbi.RegionSize;
        if (mbi.State == MEM_FREE)
            for (uintptr_t at = (a + kGrain - 1) & ~(kGrain - 1), end = std::min(next, to) & ~(kGrain - 1); at < end;)
            {
                const uintptr_t stop = std::min(end, (at / kPiece + 1) * kPiece);
                if (VirtualAlloc(reinterpret_cast<void*>(at), stop - at, MEM_RESERVE, PAGE_NOACCESS))
                    g_held[at] = stop - at;
                at = stop;
            }
        a = next;
    }
}

// Lets go of the smallest run of neighbouring pieces that has n bytes (g_heldLock held)
bool LetGo(size_t n)
{
    auto first = g_held.end(), last = g_held.end();
    size_t best = SIZE_MAX;
    for (auto i = g_held.begin(); i != g_held.end(); ++i)
    {
        size_t size = 0;
        for (auto j = i; j != g_held.end() && j->first == i->first + size; ++j)
            if ((size += j->second) >= n)
            {
                if (size < best)
                    best = size, first = i, last = std::next(j);
                break;
            }
    }
    if (best == SIZE_MAX)
        return false;
    for (auto i = first; i != last; ++i)
        VirtualFree(reinterpret_cast<void*>(i->first), 0, MEM_RELEASE);
    g_held.erase(first, last);
    return true;
}
}

// Proton hands out addresses from the bottom up, whatever the program or its process asks for: the host's own memory (the
// renderer's, vkd3d's, the shader compiler's: over 1.5 GB as the game starts) filled what only the game can't do without,
// and its threads found no room for their stacks. So what is free down there is held from the start, and the
// host's memory goes above. Windows' process is started so that it does by itself (StartSuspended in memory.cpp).
void HoldLowMemory()
{
    void* const probe = VirtualAlloc(nullptr, kGrain, MEM_RESERVE, PAGE_NOACCESS);
    const bool low = probe && uintptr_t(probe) < kTop;
    if (probe)
        VirtualFree(probe, 0, MEM_RELEASE);
    const char* const left = getenv("GT4_TEST_LOW_LEFT"); // (MB: a game that has only this much left, for tests)
    if (!low && !left)
        return;
    LowHeap(); // (its block first)
    std::lock_guard lock(g_heldLock);
    g_holding = true;
    HoldFree(kGrain, kTop);
    size_t all = 0;
    for (const auto& [at, size] : g_held)
        all += size;
    if (left)
        for (const size_t most = size_t(atoi(left)) << 20; all > most && !g_held.empty(); g_held.erase(g_held.begin()))
            all -= g_held.begin()->second; // (nobody's from here on)
    Log("low memory: %zu MB below 2 GB held for the game", all >> 20);
}

void* LowAlloc(size_t n) { return LowHeap() ? HeapAlloc(LowHeap(), 0, n) : nullptr; }
void LowFree(void* p)
{
    if (p)
        HeapFree(LowHeap(), 0, p);
}

// What the game can still have below 2 GB: what is free there and what is held for it
LowRoom LowMemoryRoom()
{
    LowRoom room;
    std::lock_guard lock(g_heldLock);
    size_t run = 0;
    MEMORY_BASIC_INFORMATION mbi{};
    for (uintptr_t a = kGrain; a < kTop && VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi)); a = uintptr_t(mbi.BaseAddress) + mbi.RegionSize)
        if (mbi.State == MEM_FREE || g_held.count(uintptr_t(mbi.AllocationBase)))
        {
            const size_t n = std::min(uintptr_t(mbi.BaseAddress) + mbi.RegionSize, kTop) - a;
            room.free += n, run += n;
            room.largest = std::max(room.largest, run);
        }
        else
            run = 0;
    return room;
}

void LogLowMemory(const char* when)
{
    const LowRoom room = LowMemoryRoom();
    Log("low memory: %zu MB free below 2 GB, the largest block %zu MB (%s)", room.free >> 20, room.largest >> 20, when);
}

HANDLE CreateGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param)
{
    // CreateThread has no say in where the stack goes. Its own system call does: ZeroBits, as a mask of the
    // address bits allowed.
    using Create = LONG(NTAPI*)(HANDLE*, ACCESS_MASK, void*, HANDLE, void*, void*, ULONG, SIZE_T, SIZE_T, SIZE_T, void*);
    static const auto create = reinterpret_cast<Create>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreateThreadEx"));
    HANDLE h = nullptr;
    LONG status = -1;
    {
        std::lock_guard lock(g_heldLock);
        // room for the stack, out of what is held. Another thread's allocation can come first: then the next piece
        for (int tries = 0; create && !h && tries < 8; tries++)
        {
            const bool room = g_holding && LetGo(stack + kGrain);
            // all of it committed from the start: 64-bit game code grows its stack without touching each page in turn
            status = create(&h, THREAD_ALL_ACCESS, nullptr, GetCurrentProcess(), reinterpret_cast<void*>(entry), param,
                            0, kTop - 1, stack, stack, nullptr);
            if (status < 0)
                h = nullptr;
            if (!room)
                break;
        }
        if (g_holding)
            HoldFree(kGrain, kTop); // the rest again, and the stacks of threads that have ended
    }
    if (!h)
    {
        Log("low memory: no thread with a stack below 2 GB (status %08lX)", status);
        LogLowMemory("now");
    }
    return h;
}
#else
HANDLE CreateGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param)
{
    return CreateThread(nullptr, stack, entry, param, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
}
#endif
}
#endif

namespace hal
{
// The same for a thread that the game waits for: without it the game would stand still with nothing to say why
HANDLE NeedGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param, const char* what)
{
    HANDLE h = CreateGameThread(stack, entry, param);
    for (int i = 0; !h && i < 10; i++) // (what filled the memory may let go of some)
        Sleep(200), h = CreateGameThread(stack, entry, param);
    if (!h)
        Fatal("no memory for a thread the game needs (%s). Close the game and start it again; if it happens again, send a report from the "
              "Report tab.", what);
    return h;
}

// A text for game code to read: the 64-bit build copies it below 2 GB (kept: the game may hold on to it)
const char* GameBytes(const char* s, size_t length)
{
#if defined(_M_X64)
    static std::mutex lock;
    static std::map<std::string, const char*> kept;
    if (!s)
        return nullptr;
    std::lock_guard guard(lock);
    const char*& p = kept[std::string(s, length)];
    if (!p)
        if (void* m = LowAlloc(length + 1))
        {
            memcpy(m, s, length);
            static_cast<char*>(m)[length] = 0;
            p = static_cast<const char*>(m);
        }
    return p ? p : "";
#else
    return s;
#endif
}
const char* GameString(const char* s) { return s ? GameBytes(s, strlen(s)) : nullptr; }
}
