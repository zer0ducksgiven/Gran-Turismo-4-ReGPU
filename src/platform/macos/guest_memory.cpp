// The PS2's memory on macOS (docs/MACOS-PLAN.md, "Phase 2").
//
// Native Apple Silicon programs get nothing below 4 GB, so the guest's addresses are offsets into a
// 5 GB window reserved anywhere: guest address a lives at gt4_guest_base + a. The game side's code
// adds the base itself (tools/macos/guestptr); the host goes through hal::Ptr / guest_ptr.
//
//   0x00600000  main RAM (32 MB, more for the bigger grid), mirrored at 0x20000000 and 0x30000000
//   0x10000000  EE registers, 0x11000000 VU memory, 0x12000000 GS privileged registers (64 KB each),
//               aliased at 0xA0000000 + address as in the Windows build
//   0x70000000  scratchpad
//   0x40000000  the low heap: blocks the game asks the host for (hal::LowAlloc)
//   0x58000000  stacks of the threads that run game code (their locals' addresses get stored as guest pointers)
//   0x60000000  a second mapping of this program's own image, so every game function and global has a
//               32-bit address too (gt4_mirror_delta = mirror - original)
// Everything the game may hold a pointer to stays below 2 GB, as on the PS2 and in the Windows build: game code
// treats addresses as signed ints in places, so one above 0x80000000 came back sign-extended (a crash in
// hScriptFunction__toString on a stack address at 0x9A8FFB20).
#include "platform/macos/win32.h"
#include "hal/game_abi.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <vector>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <pthread.h>
#include <sys/mman.h>

#include "hal/memory.h"
#include "hal/low_memory.h"
#include "host/log.h"

extern "C" {
void* gt4_guest_base = nullptr;
int64_t gt4_mirror_delta = 0;
}

namespace
{
constexpr uint64_t kWindowSize = 0x140000000ull;
constexpr uint32_t kHeapLo = 0x40000000u, kHeapHi = 0x58000000u;
constexpr uint32_t kStackLo = 0x58000000u, kStackHi = 0x60000000u;
constexpr uint64_t kImageMirror = 0x60000000ull; // up to the scratchpad at 0x70000000

uintptr_t Base() { return uintptr_t(gt4_guest_base); }

bool MapFixed(uint32_t at, size_t size)
{
    return mmap((void*)(Base() + at), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED;
}

// a second view of [from, from + size) at `to`: the same pages, so a write through one is seen through the other
bool Alias(uintptr_t to, uintptr_t from, size_t size)
{
    mach_vm_address_t a = to;
    vm_prot_t cur, max;
    return mach_vm_remap(mach_task_self(), &a, size, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE, mach_task_self(), from, FALSE, &cur, &max,
                         VM_INHERIT_NONE) == KERN_SUCCESS &&
           a == to;
}

bool g_mapped = false;

// ---- the low heap: first fit over a free list, blocks of 16-byte units with a size header ----
std::mutex g_heapLock;
uint32_t g_heapTop = kHeapLo, g_heapCommitted = kHeapLo;
std::multimap<uint32_t, uint32_t> g_free; // size -> guest address of the header
constexpr uint32_t kHeader = 16;

// ---- game thread stacks ----
struct Stack
{
    uint32_t at, size;
    HANDLE thread; // a duplicate, to know when it has finished
    ULONGLONG doneSince;
};
std::mutex g_stackLock;
std::vector<Stack> g_stacks;
uint32_t g_stackTop = kStackLo;
} // namespace

namespace hal
{
bool MacMapGuestMemory()
{
    if (g_mapped)
        return true;
    void* w = mmap(nullptr, kWindowSize + 0x10000, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (w == MAP_FAILED)
    {
        Log("memory: cannot reserve the 5 GB guest window");
        return false;
    }
    gt4_guest_base = (void*)((uintptr_t(w) + 0xFFFF) & ~uintptr_t(0xFFFF));
    // the program's image, mirrored
    unsigned long linkSize = 0;
    const uintptr_t image = uintptr_t(&_mh_execute_header);
    const uintptr_t end = uintptr_t(getsegmentdata(&_mh_execute_header, "__LINKEDIT", &linkSize)) + linkSize;
    if (end - image > 0x10000000u || !Alias(Base() + kImageMirror, image, end - image))
    {
        Log("memory: cannot mirror the program image (%zu MB)", size_t((end - image) >> 20));
        return false;
    }
    gt4_mirror_delta = int64_t(Base() + kImageMirror) - int64_t(image);
    // GT4_GUARD_HOST=<host_pages.txt>: the mirror's pages that hold only the host's own data become read-only, so a
    // game write landing on them through a bad guest address faults where it happens (tools/macos/link_mac.py)
    if (const char* guard = getenv("GT4_GUARD_HOST"))
        if (FILE* f = fopen(guard, "r"))
        {
            unsigned long long lo, hi;
            size_t pages = 0;
            while (fscanf(f, "%llx %llx", &lo, &hi) == 2)
                if (hi <= uint64_t(end - image) && mprotect((void*)(Base() + kImageMirror + lo), hi - lo, PROT_READ) == 0)
                    pages += (hi - lo) >> 14;
            fclose(f);
            Log("memory: %zu host data pages read-only in the image mirror (GT4_GUARD_HOST)", pages);
        }
    // main RAM and its uncached mirrors
    const uint32_t ram = GuestRamSize() - kRamFirst;
    if (!MapFixed(kRamFirst, ram) || !Alias(Base() + kUncachedMirror + kRamFirst, Base() + kRamFirst, ram) ||
        !Alias(Base() + kUncachedAccelMirror + kRamFirst, Base() + kRamFirst, ram))
    {
        Log("memory: cannot map guest RAM");
        return false;
    }
    if (!MapFixed(kScratchpad, 64u << 10))
        return false;
    for (const uint32_t at : { kEeRegisters, kVuMemory, kGsPrivileged })
        if (!MapFixed(at, 0x10000) || !Alias(Base() + 0xA0000000u + at, Base() + at, 0x10000))
        {
            Log("memory: cannot map the register window at 0x%08X", at);
            return false;
        }
    volatile uint32_t* probe = reinterpret_cast<volatile uint32_t*>(Ptr(kRamFirst));
    *probe = 0x47543450;
    const bool mirrored = *reinterpret_cast<volatile uint32_t*>(Ptr(kUncachedMirror + kRamFirst)) == 0x47543450 &&
                          *reinterpret_cast<volatile uint32_t*>(Ptr(kUncachedAccelMirror + kRamFirst)) == 0x47543450;
    *probe = 0;
    if (!mirrored)
    {
        Log("memory: RAM mirrors do not alias");
        return false;
    }
    Log("memory: guest window at %p, image mirror delta 0x%llX", gt4_guest_base, (unsigned long long)gt4_mirror_delta);
    return g_mapped = true;
}

bool GuestMemoryMapped() { return MacMapGuestMemory(); }
int RunWithGuestMemory() { return 0; } // no relaunch on the Mac: main maps it in this process

void* LowAlloc(size_t n)
{
    if (!n || n > 0x10000000u)
        return nullptr;
    const uint32_t need = uint32_t((n + kHeader + 15) & ~size_t(15));
    std::lock_guard lk(g_heapLock);
    auto it = g_free.lower_bound(need);
    uint32_t at;
    if (it != g_free.end())
    {
        at = it->second;
        const uint32_t have = it->first;
        g_free.erase(it);
        if (have - need >= 64) // split: the rest stays free
        {
            *reinterpret_cast<uint32_t*>(Ptr(at + need)) = have - need;
            g_free.emplace(have - need, at + need);
            *reinterpret_cast<uint32_t*>(Ptr(at)) = need;
        }
    }
    else
    {
        if (g_heapTop + need > kHeapHi)
        {
            Log("low memory: the low heap is full (%u bytes asked)", unsigned(n));
            return nullptr;
        }
        at = g_heapTop;
        g_heapTop += need;
        if (g_heapTop > g_heapCommitted)
        {
            const uint32_t to = std::min(kHeapHi, (g_heapTop + 0xFFFFFu) & ~0xFFFFFu);
            if (!MapFixed(g_heapCommitted, to - g_heapCommitted))
                return nullptr;
            g_heapCommitted = to;
        }
        *reinterpret_cast<uint32_t*>(Ptr(at)) = need;
    }
    return Ptr(at + kHeader);
}

void LowFree(void* p)
{
    if (!p)
        return;
    const uint32_t at = uint32_t(uintptr_t(p) - Base()) - kHeader;
    std::lock_guard lk(g_heapLock);
    g_free.emplace(*reinterpret_cast<uint32_t*>(Ptr(at)), at);
}

void LogLowMemory(const char* when)
{
    std::lock_guard lk(g_heapLock);
    size_t free = 0;
    for (const auto& [size, at] : g_free)
        free += size;
    Log("low memory: %u MB used of the low heap, %zu MB of it free blocks (%s)", (g_heapTop - kHeapLo) >> 20, free >> 20, when);
}

HANDLE CreateGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param)
{
    const uint32_t size = uint32_t(std::max<size_t>(stack, 256u << 10) + 0x3FFF) & ~0x3FFFu;
    uint32_t at = 0;
    {
        std::lock_guard lk(g_stackLock);
        // a finished thread's stack, once it has surely left it
        const ULONGLONG now = GetTickCount64();
        for (Stack& s : g_stacks)
        {
            if (s.thread && WaitForSingleObject(s.thread, 0) == WAIT_OBJECT_0)
            {
                CloseHandle(s.thread);
                s.thread = nullptr;
                s.doneSince = now;
            }
            if (!at && !s.thread && s.size == size && now - s.doneSince > 200)
            {
                at = s.at;
                s.doneSince = ~0ull; // taken
            }
        }
        g_stacks.erase(std::remove_if(g_stacks.begin(), g_stacks.end(), [&](const Stack& s) { return s.at == at && s.doneSince == ~0ull; }),
                       g_stacks.end());
        if (!at)
        {
            if (g_stackTop + size > kStackHi)
            {
                Log("memory: no room left for game thread stacks");
                return nullptr;
            }
            at = g_stackTop;
            g_stackTop += size;
            if (!MapFixed(at, size))
                return nullptr;
        }
    }
    HANDLE h = gt4_create_thread_on_stack(Ptr(at), size, entry, param);
    if (h)
    {
        HANDLE dup = nullptr;
        DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &dup, 0, FALSE, DUPLICATE_SAME_ACCESS);
        std::lock_guard lk(g_stackLock);
        g_stacks.push_back({ at, size, dup, 0 });
    }
    return h;
}
} // namespace hal

// game code (src/game/override/libstream/unit_005676B0/func_00575C78.cpp): the end of guest RAM
extern "C" unsigned GT4_GAME_ABI gt4_guest_ram_top(void) { return hal::GuestRamSize(); }
// no other program's memory inside the window on the Mac
extern "C" int GT4_GAME_ABI gt4_guest_hole(int, unsigned*, unsigned*) { return 0; }
