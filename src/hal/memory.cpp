#include <initializer_list>
#include <utility>
#include "memory.h"

#include <windows.h>

#include "host/log.h"

static_assert(sizeof(void*) == 4, "the guest memory map needs a 32-bit process");

// Why a relaunch: by the time main() runs, Windows has put the main stack, the process heap, NLS
// tables and loader thread stacks across 0x00100000-0x02000000. So the process starts itself again
// suspended, maps the guest RAM views into that child at their addresses before its loader runs
// (it then puts its own allocations elsewhere), resumes it and waits. The child is the game.
namespace hal
{
namespace
{
struct View
{
    uint32_t address, offset, size;
};
constexpr uint32_t kViewSize = kRamSize - kRamFirst;
constexpr View kViews[] = {
    { kRamFirst, kRamFirst, kViewSize },
    { kUncachedMirror + kRamFirst, kRamFirst, kViewSize },
    { kUncachedAccelMirror + kRamFirst, kRamFirst, kViewSize },
#if GT4_SPECII
    // The Spec II build runs the game's own MIPS translated, which also reaches RAM through the
    // kernel segments KSEG0 (0x80000000, cached) and KSEG1 (0xA0000000, uncached).
    { 0x80000000u + kRamFirst, kRamFirst, kViewSize },
    { 0xA0000000u + kRamFirst, kRamFirst, kViewSize },
#endif
};

void LogOccupant(HANDLE process, uint32_t address, uint32_t size)
{
    MEMORY_BASIC_INFORMATION mbi{};
    for (uintptr_t a = address; a < uintptr_t(address) + size;)
    {
        if (!VirtualQueryEx(process, reinterpret_cast<void*>(a), &mbi, sizeof(mbi)))
            break;
        if (mbi.State != MEM_FREE)
            Log("memory:   in use: %p-%p (allocation %p, state 0x%lX, type 0x%lX)", mbi.BaseAddress,
                reinterpret_cast<void*>(uintptr_t(mbi.BaseAddress) + mbi.RegionSize), mbi.AllocationBase, mbi.State, mbi.Type);
        a = uintptr_t(mbi.BaseAddress) + mbi.RegionSize;
    }
}

// Wine (Linux, macOS): MapViewOfFile2 into another process is a stub there (MapViewOfFileNuma2
// aborts the program), so the views go in through ntdll (MapViewInto)
bool UnderWine()
{
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version");
}

// the register windows (plain memory)
constexpr std::pair<uint32_t, uint32_t> kWindows[] = { { kEeRegisters, 0x10000 }, { kVuMemory, 0x10000 }, { kGsPrivileged, 0x10000 } };

// One view of the RAM section at its address in the (suspended) game process: MapViewOfFile2, or
// under Wine ntdll's NtMapViewOfSection, which Wine carries out in the other process for us
void* MapViewInto(HANDLE ram, HANDLE process, const View& v, bool wine)
{
    if (!wine)
        return MapViewOfFile2(ram, process, v.offset, Ptr(v.address), v.size, 0, PAGE_READWRITE);
    using MapFn = LONG(NTAPI*)(HANDLE, HANDLE, void**, ULONG_PTR, SIZE_T, LARGE_INTEGER*, SIZE_T*, DWORD, ULONG, ULONG);
    static const auto map = reinterpret_cast<MapFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtMapViewOfSection"));
    void* base = Ptr(v.address);
    LARGE_INTEGER offset{};
    offset.QuadPart = v.offset;
    SIZE_T size = v.size;
    const LONG status = map ? map(ram, process, &base, 0, 0, &offset, &size, 2 /* ViewUnmap */, 0, PAGE_READWRITE) : -1;
    if (status < 0)
    {
        Log("memory: NtMapViewOfSection status 0x%08lX", static_cast<unsigned long>(status));
        return nullptr;
    }
    return base;
}
}

bool GuestMemoryMapped()
{
    // Set by the launcher for the child only; without it something else may sit at these
    // addresses (a read-only system mapping can start exactly at 0x00100000).
    if (!GetEnvironmentVariableW(L"GT4_GUEST_PROCESS", nullptr, 0))
        return false;
    MEMORY_BASIC_INFORMATION mbi{};
    for (const View& v : kViews)
        if (!VirtualQuery(Ptr(v.address), &mbi, sizeof(mbi)) || mbi.Type != MEM_MAPPED || mbi.AllocationBase != Ptr(v.address) ||
            mbi.RegionSize < v.size || mbi.Protect != PAGE_READWRITE)
        {
            Log("memory: guest RAM view at 0x%08X is missing in the game process", v.address);
            return false;
        }
    // A write through the cached address must be visible through both uncached mirrors.
    volatile uint32_t* probe = reinterpret_cast<volatile uint32_t*>(Ptr(kRamFirst));
    const uint32_t old = *probe;
    *probe = 0x47543450;
    const bool mirrored = *reinterpret_cast<volatile uint32_t*>(Ptr(kUncachedMirror + kRamFirst)) == 0x47543450 &&
                          *reinterpret_cast<volatile uint32_t*>(Ptr(kUncachedAccelMirror + kRamFirst)) == 0x47543450;
    *probe = old;
    if (!mirrored)
        Log("memory: RAM mirrors do not alias");
    return mirrored;
}

int RunWithGuestMemory()
{
    const bool wine = UnderWine();
    HANDLE ram = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, kRamSize, nullptr);
    if (!ram)
    {
        Log("memory: CreateFileMapping failed (%lu)", GetLastError());
        return 3;
    }
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    STARTUPINFOW si{ sizeof(si) };
    PROCESS_INFORMATION pi{};
    SetEnvironmentVariableW(L"GT4_GUEST_PROCESS", L"1"); // inherited by the child only
    const BOOL started = CreateProcessW(exe, GetCommandLineW(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi);
    SetEnvironmentVariableW(L"GT4_GUEST_PROCESS", nullptr);
    if (!started)
    {
        Log("memory: cannot start the game process (%lu)", GetLastError());
        return 3;
    }
    bool ok = true;
    for (const View& v : kViews)
    {
        void* p = MapViewInto(ram, pi.hProcess, v, wine);
        if (p != reinterpret_cast<void*>(uintptr_t(v.address)))
        {
            Log("memory: cannot map 0x%08X-0x%08X into the game process (%lu)", v.address, v.address + v.size, GetLastError());
            LogOccupant(pi.hProcess, v.address, v.size);
            ok = false;
            break;
        }
    }
    if (ok && VirtualAllocEx(pi.hProcess, Ptr(kScratchpad), 64u << 10, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != Ptr(kScratchpad))
    {
        Log("memory: cannot allocate the scratchpad at 0x%08X (%lu)", kScratchpad, GetLastError());
        ok = false;
    }
    // Hardware register windows as plain memory: EE registers (timers, DMAC, INTC, VIF/GIF
    // FIFOs), VU micro/data memory, GS privileged registers. The native device thread
    // (src/hal/devices.cpp) acts on what the game writes there, as the hardware runs beside the CPU.
#if GT4_SPECII
    // Spec II: each window is a section seen at its address and through KSEG1 (0xA0000000 + address),
    // where the game's translated library code also writes registers.
    for (const auto& [address, size] : kWindows)
    {
        if (!ok)
            break;
        HANDLE window = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, size, nullptr);
        for (const uint32_t at : { address, 0xA0000000u + address })
        {
            const View v{ at, 0, size };
            if (!window || MapViewInto(window, pi.hProcess, v, wine) != Ptr(at))
            {
                Log("memory: cannot map the register window at 0x%08X (%lu)", at, GetLastError());
                LogOccupant(pi.hProcess, at, size);
                ok = false;
                break;
            }
        }
        if (window)
            CloseHandle(window);
    }
    for (const auto& [address, size] : std::initializer_list<std::pair<uint32_t, uint32_t>>{})
#else
    for (const auto& [address, size] : kWindows)
#endif
    {
        if (ok && VirtualAllocEx(pi.hProcess, Ptr(address), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != Ptr(address))
        {
            Log("memory: cannot allocate the register window at 0x%08X (%lu)", address, GetLastError());
            LogOccupant(pi.hProcess, address, size);
            ok = false;
        }
    }
    CloseHandle(ram); // the child's views keep the section alive
    if (!ok)
    {
        TerminateProcess(pi.hProcess, 3);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 3;
    }
    Log("memory: guest RAM mapped into the game process (pid %lu), starting it", pi.dwProcessId);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 3;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return int(code);
}
}
