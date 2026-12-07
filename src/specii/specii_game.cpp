// The Spec II build's game loader and start-up (gt4pc-specii.exe; docs/SPEC-II-STAGE2.md). It stands
// in for src/hal/game.cpp: the game is Spec II's SCUS_974.36, an ELF, read from the player's disc. The
// exe holds a translation of the GT4 Online beta's own code (tools/recomp_full.py, gt4specii_gen.lib,
// the EE's registers in a context: src/specii/ee_ctx.h); what Spec II changes in that code, and its
// start-up hook, run in the interpreter (rt/interp.c).
// Code pointers in its data stay PS2 addresses (no relocation): the runtime (rt/specii_rt.c) calls
// them through the translated function table.
#include "hal/game.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "disc/iso9660.h"
#include "hal/iop.h"
#include "hal/ipu.h"
#include "hal/kernel.h"
#include "hal/memory.h"
#include "host/log.h"

extern "C" void gt4_fpe_thread_init();
extern "C" void gt4_watch_enter(const char* name); // main.cpp
extern "C" void gt4s_boot(void);                   // rt/specii_rt.c
extern "C" void gt4s_code_put(uint32_t addr, const void* src, uint32_t bytes); // rt/interp.c
extern "C" uint32_t gt4s_code_scan(void);

// --- what the runtime (rt/*.c) asks of the host ----------------------------------------------------
namespace
{
DWORD g_tls = TlsAlloc();
}
extern "C" void* gt4s_tls_get(void) { return TlsGetValue(g_tls); }
extern "C" void gt4s_tls_set(void* p) { TlsSetValue(g_tls, p); }
extern "C" uint32_t gt4s_alloc_guest(uint32_t bytes)
{
    void* p = VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!p)
        Fatal("specii: cannot allocate %u bytes for a game context", bytes);
    return uint32_t(uintptr_t(p));
}
// COP0 Count: the EE's 294.912 MHz cycle counter
extern "C" uint32_t gt4s_cop0_count(void)
{
    static LARGE_INTEGER freq, start;
    static std::once_flag once;
    std::call_once(once, [] {
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&start);
    });
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return uint32_t(double(now.QuadPart - start.QuadPart) * 294912000.0 / double(freq.QuadPart));
}
// the EE bus clock (147.456 MHz) as the SDK's GetSystemTime counts it
extern "C" uint64_t gt4s_bus_cycles(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return uint64_t(double(now.QuadPart) * (147456000.0 / double(freq.QuadPart)));
}
extern "C" uint32_t gt4s_host_tid(void) { return GetCurrentThreadId(); }
extern "C" void gt4_kernel_poll(void) { hal::KernelPoll(); }
extern "C" void gt4s_fatal(const char* what, uint32_t a, uint32_t b) { Fatal("specii: %s (%08X %08X)", what, a, b); }

// --- what host code expects of the game module (src/hal/game.cpp in the retail build) ---------------
extern "C" void gt4_dbg(const char* fmt, ...)
{
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Log("dbg: %s", buf);
}
extern "C" void gt4_recomp_dump() {}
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
extern "C" int gt4_envflag(const char* name)
{
    char buf[16];
    DWORD n = GetEnvironmentVariableA(name, buf, sizeof buf);
    return n > 0 && n < sizeof buf && !(n == 1 && buf[0] == '0');
}

namespace hal
{
void* NativeFunction(uint32_t) { return nullptr; }
uint32_t RelocateCodePointers(uint32_t, uint32_t) { return 0; }

namespace
{
#pragma pack(push, 1)
struct ElfHeader
{
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version, entry, phoff, shoff, flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct ElfPhdr
{
    uint32_t type, offset, vaddr, paddr, filesz, memsz, flags, align;
};
#pragma pack(pop)
}

// Spec II's SCUS_974.36 (the whole game, an ELF) at its addresses. Code below kRamFirst (not mapped)
// goes to the interpreter's shadow of it; everything from there on (the code segment's tail: VU
// microcode, .ctors; the data; the hook module) is placed, and .bss is zeroed. Then the translated
// functions are checked against the code as loaded.
bool LoadGame(const std::filesystem::path& disc)
{
    IsoImage iso;
    if (!iso.Open(disc))
        return false;
    auto elfEntry = iso.Find("SCUS_974.36");
    if (!elfEntry)
    {
        Log("specii: no SCUS_974.36 on %s", disc.string().c_str());
        return false;
    }
    const std::vector<uint8_t> elf = iso.ReadFile(*elfEntry);
    ElfHeader h{};
    if (elf.size() < sizeof h || (memcpy(&h, elf.data(), sizeof h), memcmp(h.ident, "\x7F" "ELF", 4) != 0))
    {
        Log("specii: SCUS_974.36 is not an ELF (is this the Spec II disc? the plain beta's game is in CORE.GT4)");
        return false;
    }
    if (h.entry != 0x00100008)
        Log("specii: unexpected entry point 0x%08X", h.entry);
    uint32_t first = ~0u, last = 0;
    for (int i = 0; i < h.phnum; i++)
    {
        ElfPhdr p{};
        const size_t at = size_t(h.phoff) + size_t(i) * h.phentsize;
        if (at + sizeof p > elf.size())
            break;
        memcpy(&p, elf.data() + at, sizeof p);
        if (p.type != 1 || !p.memsz) // PT_LOAD
            continue;
        const uint32_t end = p.vaddr + p.memsz;
        if (end > kRamSize || p.offset + p.filesz > elf.size() || p.filesz > p.memsz)
        {
            Log("specii: segment 0x%08X+0x%X does not fit", p.vaddr, p.memsz);
            return false;
        }
        if (p.vaddr < kRamFirst)
            gt4s_code_put(p.vaddr, elf.data() + p.offset, std::min(p.filesz, kRamFirst - p.vaddr));
        if (end <= kRamFirst)
            continue;
        const uint32_t from = std::max(p.vaddr, kRamFirst);
        const uint32_t fileEnd = p.vaddr + p.filesz;
        if (from < fileEnd)
            memcpy(Ptr(from), elf.data() + p.offset + (from - p.vaddr), fileEnd - from);
        if (std::max(from, fileEnd) < end)
            memset(Ptr(std::max(from, fileEnd)), 0, end - std::max(from, fileEnd));
        Log("specii: segment 0x%08X-0x%08X placed from 0x%08X (file 0x%X bytes)", p.vaddr, end, from, p.filesz);
        first = std::min(first, from);
        last = std::max(last, end);
    }
    if (first == ~0u)
    {
        Log("specii: SCUS_974.36 has nothing to load");
        return false;
    }
    if (*reinterpret_cast<const uint32_t*>(Ptr(0x0065FBB8)) != 0x0073C1F0)
        Log("specii: the image's $gp word is %08X, not the 0x0073C1F0 the build was translated for",
            *reinterpret_cast<const uint32_t*>(Ptr(0x0065FBB8)));
    Log("specii: game image 0x%08X-0x%08X loaded", first, last);
    gt4s_code_scan();
    CdvdInit(disc.c_str());
    PadInit();
    PdiInit();
    McInit();
    SoundInit();
    BgmInit();
    IpuInit();
    return true;
}

namespace
{
DWORD WINAPI GameThread(void*)
{
    gt4_fpe_thread_init();
    gt4_watch_enter("@start");
    KernelInit();
    Log("specii: -> crt0 (0x00100008)");
    gt4s_boot();
    Log("specii: game returned from crt0");
    return 0;
}

HANDLE g_thread = nullptr;
}

bool StartGame()
{
    g_thread = CreateThread(nullptr, 64u << 20, GameThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    return g_thread != nullptr;
}

bool GameRunning() { return g_thread && WaitForSingleObject(g_thread, 0) == WAIT_TIMEOUT; }
unsigned StubCalls() { return 0; }
}
