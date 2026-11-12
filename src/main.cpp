// GT4 PC: entry point.
//   gt4pc                     window + calibration frame (until the GS back end draws the game)
//   gt4pc --check-disc <iso>  verifies the disc image and unpacks CORE.GT4
#include <set>
#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <bcrypt.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "disc/core_gt4.h"
#include "disc/iso9660.h"
#include "host/gs_renderer.h"
#include "hal/dmac.h"
#include "hal/gs.h"
#include "hal/kernel.h"
#include "hal/vu0.h"
#include "hal/memory.h"
#if GT4_HAVE_GAME
#include "hal/game.h"
#endif
#include "host/log.h"
#include "host/presenter.h"
#include "host/settings.h"

extern "C" void gt4_recomp_dump(); // src/hal/game.cpp (GT4_RECOMP_TRACE)

namespace
{
// SCUS-97328 v1.01, CORE.GT4 as on disc (gt4-decomp orig/README.md).
constexpr const char* kCoreSha1 = "30031137ce494323816bb707b90d3ec0d07937d2";

std::string Sha1Hex(const std::vector<uint8_t>& data)
{
    uint8_t hash[20] = {};
    BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(data.data()), ULONG(data.size()), hash, sizeof(hash));
    char hex[41];
    for (int i = 0; i < 20; i++)
        snprintf(hex + i * 2, 3, "%02x", hash[i]);
    return hex;
}

int CheckDisc(const std::filesystem::path& path)
{
    IsoImage iso;
    if (!iso.Open(path))
        return 1;
    Log("disc: volume '%s'", iso.VolumeId().c_str());
    auto core = iso.Find("CORE.GT4");
    if (!core)
    {
        Log("disc: no CORE.GT4 in the root directory: not a GT4 disc");
        return 1;
    }
    const std::vector<uint8_t> packed = iso.ReadFile(*core);
    const std::string sha = Sha1Hex(packed);
    const bool known = sha == kCoreSha1;
    Log("disc: CORE.GT4 %u bytes, SHA-1 %s (%s)", core->size, sha.c_str(), known ? "SCUS-97328 v1.01" : "UNKNOWN version, unsupported");
    CoreImage image;
    std::string error;
    if (!UnpackCore(packed, image, error))
    {
        Log("disc: CORE.GT4 does not unpack: %s", error.c_str());
        return 1;
    }
    Log("disc: entry 0x%08X, boot flags 0x%04X, %zu sections", image.entry, image.bootFlags, image.sections.size());
    for (const CoreSection& s : image.sections)
    {
        Log("disc:   0x%08X - 0x%08X  (%zu bytes)", s.address, uint32_t(s.address + s.bytes.size()), s.bytes.size());
        // Data is placed at its original address in the guest RAM map and read back through the
        // mirror. Code is not: the port runs native code (memory.h).
        if (s.address < hal::kRamFirst)
            continue;
        memcpy(hal::Ptr(s.address), s.bytes.data(), s.bytes.size());
        if (memcmp(hal::Ptr(hal::kUncachedMirror + s.address), s.bytes.data(), s.bytes.size()) != 0)
        {
            Log("disc: section at 0x%08X did not land in guest RAM", s.address);
            return 1;
        }
    }
    Log("disc: data placed at its original addresses");
    for (const char* name : { "SYSTEM.CNF", "GT4.VOL" })
        if (auto e = iso.Find(name))
            Log("disc: %s %u bytes", name, e->size);
        else
            Log("disc: %s missing", name);
    return known ? 0 : 2;
}

// Logs a crash's code, address and registers, then lets it end the process. Addresses resolve to
// game functions through build\Release\gt4pc.map (tools/addr2func.py).
// The EE's div never traps (dividing by zero leaves LO/HI undefined, the game carries on); x86's
// div/idiv does. Finish such a division in game code as the EE does: quotient and remainder 0
// here (what the game sees is undefined either way), and step past the instruction.
bool SkipDivideByZero(CONTEXT* c)
{
    const uint8_t* p = reinterpret_cast<const uint8_t*>(uintptr_t(c->Eip));
    int n = 0;
    if (p[n] == 0x66)
        n++;
    if (p[n] != 0xF7 && p[n] != 0xF6)
        return false;
    const uint8_t modrm = p[n + 1];
    const int reg = (modrm >> 3) & 7, mod = modrm >> 6, rm = modrm & 7;
    if (reg != 6 && reg != 7)
        return false;
    n += 2;
    if (mod != 3 && rm == 4)
    {
        const uint8_t sib = p[n++];
        if (mod == 0 && (sib & 7) == 5)
            n += 4;
    }
    if (mod == 1)
        n += 1;
    else if (mod == 2 || (mod == 0 && rm == 5))
        n += 4;
    static int logged = 0;
    if (logged++ < 20)
        Log("game: division by zero at 0x%08lX, result 0 (the EE does not trap)", c->Eip);
    c->Eax = 0;
    c->Edx = 0;
    c->Eip += n;
    return true;
}

// GT4_WATCH=<hex offset>@<recompiled function>: when that function is first entered
// (GT4_RECOMP_TRACE must be on), a hardware write watchpoint is set, in that thread, on the 4 bytes
// that far below its stack base (the crash report logs the base of the crashing thread). Each
// write of 0 there is logged with the writer's eip and esp: finds what zeroes a return address.
// The watch must be armed late and in one thread: under WOW64 the system's own 64-bit code writes
// to a shallow thread's stack, and a trap there cannot be handled.
DWORD g_watchOffset = 0;
// GT4_WATCH=abs:<hex address>@<recompiled function>: the same, on an absolute address (a heap
// object's field); every write is logged with its value and the code addresses on the stack.
DWORD g_watchAbs = 0;
char g_watchAt[64];
const DWORD kWatchArm = 0xE0475434;

// GT4_WATCH_EXEC=<hex ps2 address>[,<hex>[,<hex>]] (task 4.2): hardware execute breakpoints (Dr1..Dr3,
// Dr0 stays the data watch) on the native versions of those game functions, in every thread (a helper
// thread arms new threads as they appear). Each hit logs the calling thread and the first arguments
// (cdecl, at esp+4..), and for an argument that points into RAM the fields the race start depends on,
// read both as a RaceBase (+0x6C organization, +0xD48) and as the organization (+0xB0 +0xB4 +0xBC +0x900).
// Reads only; the first 24 hits of each address are logged, then every 256th.
DWORD g_execAddr[3];
DWORD g_execNative[3];
int g_execCount = 0;
std::atomic<unsigned> g_execHits[3];
volatile DWORD g_execDataAddr = 0, g_execDataOwner = 0; // the GT4_WATCH_EXEC_DATA address and the thread that armed it

bool RamPtr(DWORD p)
{
    return p >= 0x00100000 && p < 0x01FFFF00 && !(p & 3);
}
DWORD RamWord(DWORD p)
{
    return RamPtr(p) ? *reinterpret_cast<const DWORD*>(uintptr_t(p)) : 0xDEADDEAD;
}
void ExecWatchHit(CONTEXT* c, int slot)
{
    const unsigned n = ++g_execHits[slot];
    if (n > 24 && (n & 255))
        return;
    const DWORD* sp = reinterpret_cast<const DWORD*>(uintptr_t(c->Esp));
    const DWORD a0 = sp[1], a1 = sp[2], a2 = sp[3];
    Log("watchexec: %08lX hit %u thread %lu a0 %08lX a1 %08lX a2 %08lX ret %08lX", g_execAddr[slot], n, GetCurrentThreadId(), a0, a1, a2, sp[0]);
    if (RamPtr(a0))
    {
        const DWORD org = RamWord(a0 + 0x6C);
        Log("watchexec:   a0 as RaceBase: +6C org %08lX +D48 %08lX +CC8 %08lX +CD0 %08lX; org +B0 %08lX +B4 %08lX +BC %08lX +900 %08lX", org,
            RamWord(a0 + 0xD48), RamWord(a0 + 0xCC8), RamWord(a0 + 0xCD0), RamWord(org + 0xB0), RamWord(org + 0xB4), RamWord(org + 0xBC),
            RamWord(org + 0x900));
        Log("watchexec:   a0 as org: +B0 %08lX +B4 %08lX +BC %08lX +900 %08lX", RamWord(a0 + 0xB0), RamWord(a0 + 0xB4), RamWord(a0 + 0xBC),
            RamWord(a0 + 0x900));
    }
    // GT4_WATCH_EXEC_DATA=R<hex>|O<hex>: on the first hit of the first address, also write-watch (Dr0, this
    // thread, same log as GT4_WATCH=abs:) the word at that offset in a0 taken as the RaceBase (R) or
    // as the organization at RaceBase+0x6C (O), so the object addresses need not be known beforehand.
    char dv[32];
    if (n == 1 && slot == 0 && RamPtr(a0) && !g_watchAbs && GetEnvironmentVariableA("GT4_WATCH_EXEC_DATA", dv, sizeof(dv)) && dv[0])
    {
        const DWORD off = strtoul(dv + 1, nullptr, 16);
        const DWORD base = (dv[0] == 'O' || dv[0] == 'o') ? RamWord(a0 + 0x6C) : a0;
        if (RamPtr(base))
        {
            g_watchAbs = base + off;
            g_watchOffset = 1;
            g_execDataOwner = GetCurrentThreadId();
            g_execDataAddr = g_watchAbs;
            c->Dr0 = g_watchAbs;
            c->Dr7 = (c->Dr7 & ~0xF0003ul) | 1 | (1ul << 16) | (3ul << 18);
            c->ContextFlags |= CONTEXT_DEBUG_REGISTERS;
            Log("watchexec: data watch armed on %08lX (%c+%lX), holds %08lX", g_watchAbs, dv[0], off, RamWord(g_watchAbs));
        }
    }
    LogFlush();
}
DWORD WINAPI ExecWatchThread(LPVOID)
{
    std::set<DWORD> armed, dataArmed;
    DWORD dataAddr = 0;
    for (;;)
    {
        Sleep(200);
        if (g_execDataAddr != dataAddr)
            dataArmed.clear(), dataAddr = g_execDataAddr;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE)
            continue;
        THREADENTRY32 te = { sizeof(te) };
        for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
        {
            if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == GetCurrentThreadId())
                continue;
            const bool needExec = !armed.count(te.th32ThreadID);
            const bool needData = dataAddr && !dataArmed.count(te.th32ThreadID) && te.th32ThreadID != g_execDataOwner;
            if (!needExec && !needData)
                continue;
            HANDLE th = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, te.th32ThreadID);
            if (!th)
                continue;
            if (SuspendThread(th) != DWORD(-1))
            {
                CONTEXT c = {};
                c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
                if (GetThreadContext(th, &c))
                {
                    DWORD* dr[3] = { &c.Dr1, &c.Dr2, &c.Dr3 };
                    if (needData)
                    {
                        c.Dr0 = dataAddr; // same write watch as the owning thread
                        c.Dr7 = (c.Dr7 & ~0xF0003ul) | 1 | (1ul << 16) | (3ul << 18);
                        dataArmed.insert(te.th32ThreadID);
                        Log("watchexec: data watch armed in thread %lu", te.th32ThreadID);
                    }
                    for (int i = 0; needExec && i < g_execCount; i++)
                    {
                        *dr[i] = g_execNative[i];
                        c.Dr7 = (c.Dr7 & ~((0xFul << (20 + i * 4)) | (3ul << ((i + 1) * 2)))) | (1ul << ((i + 1) * 2)); // execute, 1 byte
                    }
                    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
                    if (SetThreadContext(th, &c) && needExec)
                    {
                        armed.insert(te.th32ThreadID);
                        Log("watchexec: armed thread %lu", te.th32ThreadID);
                    }
                }
                ResumeThread(th);
            }
            CloseHandle(th);
        }
        CloseHandle(snap);
    }
}
void ExecWatchStart()
{
    char buf[96];
    if (!GetEnvironmentVariableA("GT4_WATCH_EXEC", buf, sizeof(buf)))
        return;
    char* save = nullptr;
    for (char* t = strtok_s(buf, ",", &save); t && g_execCount < 3; t = strtok_s(nullptr, ",", &save))
    {
        const DWORD ps2 = strtoul(t, nullptr, 16);
        void* native = hal::NativeFunction(ps2);
        Log("watchexec: %08lX -> native %p", ps2, native);
        if (native)
        {
            g_execAddr[g_execCount] = ps2;
            g_execNative[g_execCount++] = DWORD(uintptr_t(native));
        }
    }
    if (g_execCount)
        CreateThread(nullptr, 0, ExecWatchThread, nullptr, 0, nullptr);
}

void WatchStart()
{
    char buf[96];
    if (GetEnvironmentVariableA("GT4_WATCH", buf, sizeof(buf)))
    {
        int vfn = 0;
        if (!strncmp(buf, "vu0:", 4) && sscanf(buf + 4, "%d@%63s", &vfn, g_watchAt) == 2 && vfn >= 0 && vfn < 32)
        {
            // GT4_WATCH=vu0:<vf index>@<fn>: lane x of that VU0 register (the shared native/recompiled
            // file, hal::Vu0()); with GT4_WATCH_NAN set only writes that leave a NaN are logged
            g_watchAbs = DWORD(uintptr_t(&hal::Vu0().vf[vfn]));
            g_watchOffset = 1;
        }
        else if (!strncmp(buf, "abs:", 4))
        {
            sscanf(buf + 4, "%lx@%63s", &g_watchAbs, g_watchAt);
            g_watchOffset = 1;
        }
        else
            sscanf(buf, "%lx@%63s", &g_watchOffset, g_watchAt);
    }
}

}
// from gt4_recomp_enter (hal/game.cpp), in the game thread
extern "C" void gt4_watch_enter(const char* name)
{
    static std::atomic<bool> armed{ false };
    if (g_watchOffset && !strcmp(name, g_watchAt) && !armed.exchange(true))
        RaiseException(kWatchArm, 0, 0, nullptr);
}
namespace
{
LONG CALLBACK CrashHandler(EXCEPTION_POINTERS* info)
{
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if (code == kWatchArm)
    {
        CONTEXT* c = info->ContextRecord;
        c->Dr0 = g_watchAbs ? g_watchAbs : reinterpret_cast<const DWORD*>(NtCurrentTeb())[1] - g_watchOffset;
        c->Dr7 = (c->Dr7 & ~0xF0003ul) | 1 | (1ul << 16) | (3ul << 18); // L0, write, 4 bytes
        c->ContextFlags |= CONTEXT_DEBUG_REGISTERS;
        Log("watch: armed on %08lX (esp %08lX), holds %08lX", c->Dr0, c->Esp,
            g_watchAbs ? *reinterpret_cast<const DWORD*>(uintptr_t(c->Dr0)) : 0ul);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_SINGLE_STEP && g_execCount && (info->ContextRecord->Dr6 & 0xE))
    {
        CONTEXT* c = info->ContextRecord;
        for (int i = 0; i < g_execCount; i++)
            if (c->Dr6 & (2ul << i))
                ExecWatchHit(c, i);
        c->Dr6 = 0;
        c->EFlags |= 0x10000; // RF: resume past the breakpointed instruction
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == EXCEPTION_SINGLE_STEP && g_watchOffset)
    {
        // zero writes are logged at once (the crash that follows may not be reportable), each with
        // the write before it
        static int logged = 0;
        static DWORD lastEip, lastEsp, lastV;
        const CONTEXT* c = info->ContextRecord;
        const DWORD v = *reinterpret_cast<volatile DWORD*>(uintptr_t(c->Dr0));
        static const bool nanOnly = GetEnvironmentVariableA("GT4_WATCH_NAN", nullptr, 0) != 0;
        if (g_watchAbs && nanOnly && (v & 0x7F800000) != 0x7F800000)
        {
        }
        else if (g_watchAbs && logged < 60)
        {
            logged++;
            const DWORD* sp = reinterpret_cast<const DWORD*>(uintptr_t(c->Esp));
            std::string code;
            for (int k = 0; k < 160; k++)
                if (sp[k] >= 0x60001000 && sp[k] < 0x64000000)
                {
                    char b[24];
                    snprintf(b, sizeof(b), " %08lX", sp[k]);
                    code += b;
                }
            Log("watch: %08lX written before eip %08lX (esi %08lX edi %08lX); stack:%s", v, c->Eip, c->Esi, c->Edi, code.c_str());
            LogFlush();
        }
        else if (v == 0 && logged++ < 300)
        {
            Log("watch: 0 written before eip %08lX (esp %08lX); previous write %08lX before eip %08lX (esp %08lX)", c->Eip, c->Esp, lastV,
                lastEip, lastEsp);
            const DWORD* sp = reinterpret_cast<const DWORD*>(uintptr_t(c->Esp));
            Log("watch:   esi %08lX edi %08lX ecx %08lX; at esp: %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", c->Esi,
                c->Edi, c->Ecx, sp[0], sp[1], sp[2], sp[3], sp[4], sp[5], sp[6], sp[7], sp[8], sp[9], sp[10], sp[11]);
            std::string code;
            for (int k = 0; k < 96; k++)
                if (sp[k] >= 0x60001000 && sp[k] < 0x64000000)
                {
                    char b[24];
                    snprintf(b, sizeof(b), " +%X:%08lX", k * 4, sp[k]);
                    code += b;
                }
            Log("watch:   code addresses above esp:%s", code.c_str());
            LogFlush();
        }
        lastEip = c->Eip, lastEsp = c->Esp, lastV = v;
        info->ContextRecord->Dr6 = 0;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_INT_DIVIDE_BY_ZERO &&
        code != EXCEPTION_STACK_OVERFLOW && code != EXCEPTION_BREAKPOINT && code != 0xC000001D && code != EXCEPTION_PRIV_INSTRUCTION)
        return EXCEPTION_CONTINUE_SEARCH;
    if (code == EXCEPTION_INT_DIVIDE_BY_ZERO && SkipDivideByZero(info->ContextRecord))
        return EXCEPTION_CONTINUE_EXECUTION;
    // A call into the PS2 code region: a code pointer in game data (a vtable slot, a callback) to a
    // function with no native version, so relocation left it as is. Do what a generated stub does:
    // log it once and return 0 to the caller (cdecl: the caller pops the arguments).
    if (code == EXCEPTION_ACCESS_VIOLATION && info->ExceptionRecord->ExceptionInformation[1] == info->ContextRecord->Eip &&
        info->ContextRecord->Eip >= 0x00100000 && info->ContextRecord->Eip < 0x00617A14)
    {
        CONTEXT* m = info->ContextRecord;
        const DWORD ret = *reinterpret_cast<const DWORD*>(uintptr_t(m->Esp));
        static std::set<DWORD> seen;
        // a pointer that was built after load (not in the relocated data): run the native function
        if (void* native = hal::NativeFunction(m->Eip))
        {
            if (seen.insert(m->Eip).second)
                Log("game: PS2 code pointer 0x%08lX called from %08lX, running its native function", m->Eip, ret);
            m->Eip = DWORD(uintptr_t(native));
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        if (seen.insert(m->Eip).second)
            Log("game: unimplemented PS2 function 0x%08lX (through a data pointer, called from %08lX), returning 0", m->Eip, ret);
        m->Eip = ret;
        m->Esp += 4;
        m->Eax = 0;
        m->Edx = 0;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    const CONTEXT* c = info->ContextRecord;
    Log("crash: code 0x%08lX at eip 0x%08lX%s", code, c->Eip, code == EXCEPTION_ACCESS_VIOLATION ? "" : "");
    if (code == EXCEPTION_ACCESS_VIOLATION)
        Log("crash: %s address 0x%08lX", info->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
            DWORD(info->ExceptionRecord->ExceptionInformation[1]));
    Log("crash: eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX", c->Eax, c->Ebx, c->Ecx, c->Edx,
        c->Esi, c->Edi, c->Ebp, c->Esp);
    // Game memory around each register that points into EE RAM.
    {
        const DWORD regs[] = { c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp };
        const char* names[] = { "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp" };
        for (int i = 0; i < 7; i++)
        {
            const DWORD a = regs[i] & ~3u;
            if (a < 0x00618000 || a >= 0x02000000 - 0x40)
                continue;
            const DWORD* m = reinterpret_cast<const DWORD*>(uintptr_t(a - 0x20));
            Log("crash: %s-20 %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", names[i], m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7]);
            Log("crash: %s+00 %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", names[i], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15], m[16], m[17], m[18], m[19]);
        }
    }
    gt4_recomp_dump();
    Log("crash: thread stack base %08lX, game thread entry %08X", reinterpret_cast<const DWORD*>(NtCurrentTeb())[1],
        hal::ThreadFuncOfHost(GetCurrentThreadId()));
    // Return addresses on the stack that point into the executable: a rough backtrace.
    const DWORD* sp = reinterpret_cast<const DWORD*>(uintptr_t(c->Esp));
    {
        // the words at esp as they are (after a call through a bad pointer, the first is its
        // return address)
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(sp, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT)
        {
            // and the 64 bytes below: the frame of a function that just returned through a
            // clobbered return address
            int z = 0; // zero words straight below esp (a memset that ran up to the return address)
            while (z < 16384 && VirtualQuery(sp - z - 1, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT && sp[-z - 1] == 0)
                z++;
            Log("crash: %d zero words below esp; the 8 below them: %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", z,
                sp[-z - 8], sp[-z - 7], sp[-z - 6], sp[-z - 5], sp[-z - 4], sp[-z - 3], sp[-z - 2], sp[-z - 1]);
            {
                // game memory around the first distinct EE RAM pointers on the stack
                DWORD seen[12];
                int n = 0;
                for (int k = 0; k < 64 && n < 12; k++)
                {
                    const DWORD a = sp[k] & ~3u;
                    if (a < 0x00618000 || a >= 0x02000000 - 0x40)
                        continue;
                    bool dup = false;
                    for (int j = 0; j < n; j++)
                        dup |= seen[j] == a;
                    if (dup)
                        continue;
                    seen[n++] = a;
                    const DWORD* m = reinterpret_cast<const DWORD*>(uintptr_t(a - 0x20));
                    Log("crash: [%08lX-20] %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", a, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7]);
                    Log("crash: [%08lX+00] %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", a, m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15], m[16], m[17], m[18], m[19]);
                }
            }
            for (int k = -16; k < 160; k += 8)
                Log("crash: esp%+04d %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX", k * 4, sp[k], sp[k + 1], sp[k + 2], sp[k + 3],
                    sp[k + 4], sp[k + 5], sp[k + 6], sp[k + 7]);
        }
    }
    std::string trace;
    int found = 0;
    for (int i = 0; i < 4096 && found < 16; i++)
    {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(sp + i, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
            break;
        const DWORD v = sp[i];
        if (v >= 0x60001000 && v < 0x64000000)
        {
            char buf[16];
            snprintf(buf, sizeof(buf), " %08lX", v);
            trace += buf;
            found++;
        }
    }
    Log("crash: stack%s", trace.c_str());
    LogFlush();
    ExitProcess(0xDEAD);
}

std::filesystem::path ExeDir()
{
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::filesystem::path(buf).parent_path();
}
}

int wmain(int argc, wchar_t** argv)
{
    // The game's threads, the device threads and the renderer hand work to one another many times a
    // frame; on a busy machine each hand-over would wait behind other programs for a time slice (the
    // intro movie drops to two thirds speed with the processors loaded). Run ahead of normal work.
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    AddVectoredExceptionHandler(1, CrashHandler);
    if (!GetEnvironmentVariableW(L"GT4_GUEST_PROCESS", nullptr, 0))
        return hal::RunWithGuestMemory();
    if (!hal::GuestMemoryMapped())
        return 3;
    WatchStart();
    ExecWatchStart();
    Log("memory: EE RAM at 0x%08X (mirrors at 0x%08X, 0x%08X), scratchpad at 0x%08X", hal::kRamFirst, hal::kUncachedMirror + hal::kRamFirst,
        hal::kUncachedAccelMirror + hal::kRamFirst, hal::kScratchpad);
    LoadSettings(ExeDir() / "gt4.ini");
    for (int i = 1; i < argc; i++)
    {
        if (wcscmp(argv[i], L"--boot") == 0)
        {
#if GT4_HAVE_GAME
            std::filesystem::path disc = i + 1 < argc && argv[i + 1][0] != L'-' ? std::filesystem::path(argv[i + 1]) : GetSettings().disc;
            if (disc.empty() || !hal::LoadGame(disc) || !hal::StartGame())
                return 1;
            const bool headless = getenv("GT4_HEADLESS") != nullptr;
            if (!headless)
                PresenterInit();
            // GT4_RUN_SECONDS: stop after that long and describe the kernel state (headless runs)
            const char* runFor = getenv("GT4_RUN_SECONDS");
            const double stopAt = runFor ? atof(runFor) : 1e300; // game seconds, as GT4_INPUT
            ULONGLONG nextReport = GetTickCount64() + 5000;
            for (uint64_t frame = 0; hal::GameRunning(); frame++)
            {
                if (GetTickCount64() >= nextReport)
                {
                    nextReport += 5000;
                    uint64_t prims = 0, uploads = 0;
                    hal::GsStats(&prims, &uploads);
                    Log("boot: %llu vsyncs, %u stub calls, %llu DMA transfers, %llu GS primitives, %llu GS uploads",
                        (unsigned long long)hal::VsyncCount(), hal::StubCalls(), (unsigned long long)hal::DmacTransfers(),
                        (unsigned long long)prims, (unsigned long long)uploads);
                }
                if (hal::GameSeconds() >= stopAt)
                {
                    hal::KernelDescribe();
                    Log("boot: stopping after GT4_RUN_SECONDS");
                    LogFlush();
                    TerminateProcess(GetCurrentProcess(), 0);
                }
                if (headless)
                    Sleep(16);
                else if (!PresenterPump())
                    break;
                else
                {
                    // one present per game frame: wait for the next VBLANK's frame (the game's
                    // 59.94 Hz clock and the display's are not in step) rather than show a stale one
                    hal::GsWaitFrame(25);
                    GsRendererFrame();
                }
            }
            Log("boot: game thread ended, %u stub calls", hal::StubCalls());
            LogFlush();
            return 0;
#else
            Log("this build has no game code (run tools/port_link.py, then rebuild)");
            return 1;
#endif
        }
        if (wcscmp(argv[i], L"--check-disc") == 0)
        {
            std::filesystem::path disc = i + 1 < argc ? std::filesystem::path(argv[i + 1]) : GetSettings().disc;
            if (disc.empty())
            {
                Log("usage: gt4pc --check-disc <disc image>  (or set disc = ... in gt4.ini)");
                return 1;
            }
            return CheckDisc(disc);
        }
    }

    PresenterInit();
    for (uint64_t frame = 0; PresenterPump(); frame++)
        PresenterDrawTestFrame(frame);
    PresenterShutdown();
    return 0;
}
