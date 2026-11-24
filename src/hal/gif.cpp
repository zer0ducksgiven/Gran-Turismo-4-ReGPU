// GIF and VIF1, natively: the paths that carry GS packets (docs/ARCHITECTURE.md, "Graphics").
//
// GIF PATH3 (DMA channel 2) carries GIF packets straight from memory; VIF1 (channel 1) carries
// VIFcodes, whose DIRECT/DIRECTHL payloads are GIF packets (PATH2) and whose UNPACK/MSCAL feed VU1
// (its microprograms are translated ahead of time, M4; until then they are counted and skipped).
// A GIF packet is a GIFtag and its data in PACKED, REGLIST or IMAGE form; each becomes GS register
// writes or a local-memory upload for the GS back end (src/hal/gs.cpp).
#include "hal/gif.h"

#include <windows.h>

#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

#include "hal/dmac.h"
#include "hal/gs.h"
#include "hal/kernel.h"
#include "hal/vu1.h"
#include "host/log.h"

namespace
{
struct GifState
{
    // a packet can span transfers: the current tag and how far into it we are
    bool inPacket = false;
    uint32_t nloop = 0, nreg = 0, flg = 0, loop = 0, reg = 0;
    uint64_t regs = 0;
    bool eop = false;
};
GifState g_path[3]; // PATH1 (unused), PATH2, PATH3

}
namespace
{
void Packed(int reg, const uint8_t* q)
{
    uint64_t lo, hi;
    memcpy(&lo, q, 8);
    memcpy(&hi, q + 8, 8);
    hal::GsPacked(reg, lo, hi);
}

// Feed `qwc` quadwords of GIF data into a path.
void GifData(GifState& s, const uint8_t* data, uint32_t qwc)
{
    const uint8_t* q = data;
    const uint8_t* end = data + size_t(qwc) * 16;
    while (q < end)
    {
        if (!s.inPacket)
        {
            uint64_t tag, regs;
            memcpy(&tag, q, 8);
            memcpy(&regs, q + 8, 8);
            q += 16;
            s.nloop = uint32_t(tag & 0x7FFF);
            s.eop = (tag >> 15) & 1;
            const bool pre = (tag >> 46) & 1;
            s.flg = uint32_t((tag >> 58) & 3);
            s.nreg = uint32_t((tag >> 60) & 0xF);
            if (s.nreg == 0)
                s.nreg = 16;
            s.regs = regs;
            s.loop = 0;
            s.reg = 0;
            if (pre && s.flg != 2)
                hal::GsWrite(0x00, (tag >> 47) & 0x7FF); // PRIM
            s.inPacket = s.nloop != 0;
            if (s.flg == 2 || s.flg == 3)
                s.nreg = 1;
            continue;
        }
        switch (s.flg)
        {
        case 0: // PACKED: one quadword per register
            Packed(int((s.regs >> (4 * s.reg)) & 0xF), q);
            q += 16;
            if (++s.reg == s.nreg)
            {
                s.reg = 0;
                s.loop++;
            }
            break;
        case 1: // REGLIST: two 64-bit register writes per quadword
            for (int half = 0; half < 2 && s.loop < s.nloop; half++)
            {
                uint64_t v;
                memcpy(&v, q + half * 8, 8);
                const int r = int((s.regs >> (4 * s.reg)) & 0xF);
                if (r != 0xE) // NOP
                    hal::GsRegisterList(r, v);
                if (++s.reg == s.nreg)
                {
                    s.reg = 0;
                    s.loop++;
                }
            }
            q += 16;
            break;
        default: // IMAGE: nloop quadwords of local-memory upload (HWREG)
        {
            const uint32_t n = std::min<uint32_t>(s.nloop - s.loop, uint32_t((end - q) / 16));
            hal::GsImage(q, n);
            q += size_t(n) * 16;
            s.loop += n;
            break;
        }
        }
        if (s.loop >= s.nloop)
            s.inPacket = false;
    }
}

// The GS thread. The GIF paths and VBLANK queue their data here, copied, in order; one thread
// feeds it to the GS back end (src/hal/gs.cpp), which then has a single owner. The DMA thread
// goes on with VIF1/VU1 meanwhile (the GS used to be half its time).
enum : uint32_t { kRecPath1, kRecPath2, kRecPath3, kRecEndFrame };
struct GsQueue
{
    std::mutex m;
    std::condition_variable work, space, idle;
    std::vector<uint8_t> buf;
    bool busy = false, started = false;
} g_gsq;
constexpr size_t kQueueLimit = 16u << 20;

void RunRecords(const uint8_t* p, const uint8_t* end)
{
    while (p < end)
    {
        uint32_t kind, qwc;
        memcpy(&kind, p, 4);
        memcpy(&qwc, p + 4, 4);
        const uint8_t* data = p + 16;
        p = data + size_t(qwc) * 16;
        if (kind == kRecEndFrame)
        {
            uint64_t priv[4];
            memcpy(priv, data, sizeof priv);
            hal::GsCloseFrame(priv);
        }
        else if (kind == kRecPath1)
        {
            // XGKICK: through the packet with EOP (the copy holds exactly that)
            GifState& s = g_path[0];
            s.inPacket = false;
            for (uint32_t n = 0; n < qwc; n++)
            {
                GifData(s, data + size_t(n) * 16, 1);
                if (!s.inPacket && s.eop)
                    break;
            }
        }
        else
            GifData(g_path[kind], data, qwc);
    }
}

DWORD WINAPI GsThread(void*)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    std::vector<uint8_t> local;
    for (;;)
    {
        {
            std::unique_lock lock(g_gsq.m);
            g_gsq.busy = false;
            if (g_gsq.buf.empty())
                g_gsq.idle.notify_all();
            g_gsq.work.wait(lock, [] { return !g_gsq.buf.empty(); });
            local.clear();
            std::swap(local, g_gsq.buf);
            g_gsq.busy = true;
            g_gsq.space.notify_all();
        }
        RunRecords(local.data(), local.data() + local.size());
    }
}

// a record: kind and size in a quadword, then the data; `wait` false never blocks (VBLANK, which
// holds the kernel lock the GS thread may need for an interrupt)
void Queue(uint32_t kind, const uint8_t* data, uint32_t qwc, bool wait = true)
{
    std::unique_lock lock(g_gsq.m);
    if (!g_gsq.started)
    {
        g_gsq.started = true;
        CloseHandle(CreateThread(nullptr, 0, GsThread, nullptr, 0, nullptr));
    }
    if (wait)
    {
        // GT4_PROF: time the EE spends waiting on the GS thread, every 5 s
        static const bool prof = getenv("GT4_PROF") != nullptr;
        if (prof && g_gsq.buf.size() >= kQueueLimit)
        {
            static LONGLONG waited = 0;
            static ULONGLONG next = GetTickCount64() + 5000;
            LARGE_INTEGER a, b, f;
            QueryPerformanceCounter(&a);
            g_gsq.space.wait(lock, [] { return g_gsq.buf.size() < kQueueLimit; });
            QueryPerformanceCounter(&b);
            waited += b.QuadPart - a.QuadPart;
            if (GetTickCount64() >= next)
            {
                QueryPerformanceFrequency(&f);
                Log("gswait: %.0f ms waiting on the GS thread over 5 s", waited * 1000.0 / f.QuadPart);
                waited = 0;
                next += 5000;
            }
        }
        g_gsq.space.wait(lock, [] { return g_gsq.buf.size() < kQueueLimit; });
    }
    const size_t at = g_gsq.buf.size();
    g_gsq.buf.resize(at + 16 + size_t(qwc) * 16);
    uint8_t* r = g_gsq.buf.data() + at;
    memset(r, 0, 16);
    memcpy(r, &kind, 4);
    memcpy(r + 4, &qwc, 4);
    memcpy(r + 16, data, size_t(qwc) * 16);
    g_gsq.work.notify_one();
}

// VIF1
struct VifState
{
    uint32_t pendingDirect = 0; // quadwords of DIRECT data still to come
    uint32_t skipWords = 0;     // words of a VU1 command's payload still to gather
    uint32_t vuCode = 0;        // that command
    std::vector<uint32_t> vuData;
    uint32_t irqCode = 0;       // a VIFcode with the interrupt bit, raised once its data is through
    std::map<uint32_t, uint32_t> mscalSeen;
};
VifState g_vif1;
bool g_vifLogged = false;

volatile uint32_t& IoReg(uint32_t address) { return *reinterpret_cast<volatile uint32_t*>(uintptr_t(address)); }
constexpr uint32_t kVif1Stat = 0x10003C00, kVif1Fbrst = 0x10003C10, kVif1Code = 0x10003C80;

// A VIFcode with bit 31 set: VIF1 stops after it (STAT.VIS, STAT.INT, CODE = the VIFcode) and
// raises the VIF1 interrupt; the game's handler reads CODE and resumes it with FBRST.STC, now or
// later (GT4 holds VIF1 there until the previous frame's FINISH). The registers are plain memory
// here, so the stall polls for the STC write; PATH3 and the other channels keep running meanwhile.
void Vif1Interrupt(uint32_t code)
{
    IoReg(kVif1Fbrst) = 0;
    IoReg(kVif1Code) = code;
    IoReg(kVif1Stat) |= 0xC00u; // VIS, INT
    hal::DmacVif1Stall(true);
    hal::RaiseIntc(hal::kIntcVif1);
    const ULONGLONG start = GetTickCount64();
    unsigned spins = 0;
    while (!(IoReg(kVif1Fbrst) & 8u))
    {
        hal::DmacServiceOthers(1);
        if (GetTickCount64() - start > 3000)
        {
            Log("vif1: interrupt %08X not acknowledged in 3 s, resuming (ch2 chcr %08X tadr %08X, %s)", code, IoReg(0x1000A000), IoReg(0x1000A030), hal::DmacPath3Held() ? "held" : "free");
            break;
        }
        if (++spins > 2000)
            Sleep(0);
        else
            YieldProcessor();
    }
    hal::DmacVif1Stall(false);
    IoReg(kVif1Fbrst) = 0;
    IoReg(kVif1Stat) &= ~0xC00u;
}

void VifWords(const uint32_t* w, uint32_t count)
{
    uint32_t i = 0;
    while (i < count)
    {
        if (g_vif1.irqCode && !g_vif1.pendingDirect && !g_vif1.skipWords)
            Vif1Interrupt(std::exchange(g_vif1.irqCode, 0u));
        if (g_vif1.pendingDirect)
        {
            const uint32_t avail = (count - i) / 4;
            const uint32_t n = std::min(avail, g_vif1.pendingDirect);
            if (n == 0)
                return; // DIRECT data is quadword aligned; a partial quadword cannot happen
            Queue(kRecPath2, reinterpret_cast<const uint8_t*>(w + i), n);
            g_vif1.pendingDirect -= n;
            i += n * 4;
            continue;
        }
        if (g_vif1.skipWords)
        {
            const uint32_t n = std::min(count - i, g_vif1.skipWords);
            g_vif1.vuData.insert(g_vif1.vuData.end(), w + i, w + i + n);
            g_vif1.skipWords -= n;
            i += n;
            if (!g_vif1.skipWords)
                hal::Vu1Command(g_vif1.vuCode, g_vif1.vuData.data(), uint32_t(g_vif1.vuData.size()));
            continue;
        }
        const uint32_t code = w[i++];
        const uint32_t cmd = (code >> 24) & 0x7F;
        const uint32_t imm = code & 0xFFFF;
        if (code & 0x80000000u)
            g_vif1.irqCode = code;
        const uint32_t num = (code >> 16) & 0xFF;
        if (cmd == 0x50 || cmd == 0x51) // DIRECT, DIRECTHL: imm quadwords of GIF data, after aligning to a quadword
        {
            while (i & 3)
                i++;
            g_vif1.pendingDirect = imm ? imm : 65536;
            continue;
        }
        if (const uint32_t words = hal::Vu1PayloadWords(code))
        {
            g_vif1.vuCode = code;
            g_vif1.vuData.clear();
            g_vif1.skipWords = words;
            continue;
        }
        if (cmd == 0x14 || cmd == 0x15)
        {
            if (g_vif1.mscalSeen[imm]++ == 0 && getenv("GT4_TRACE_RACE"))
                Log("trace: vif1 cmd %02X imm %04X first seen (vu1 pc %04X)", unsigned(cmd), unsigned(imm), unsigned(imm) * 8);
        }
        if (!hal::Vu1Command(code, nullptr, 0) && cmd != 0x00 && cmd != 0x06 && cmd != 0x07 && (cmd < 0x10 || cmd > 0x13) && !g_vifLogged)
        {
            g_vifLogged = true;
            Log("vif1: unknown VIFcode %08X", code);
        }
        (void)num;
    }
    if (g_vif1.irqCode && !g_vif1.pendingDirect && !g_vif1.skipWords)
        Vif1Interrupt(std::exchange(g_vif1.irqCode, 0u));
}
}

namespace hal
{
// XGKICK: GIF packets from VU1 data memory starting at quadword `qaddr`, through the one with EOP
uint32_t g_path1Kicks = 0;
void GifPath1(const uint8_t* mem, uint32_t qaddr)
{
    g_path1Kicks++;
    // the packets' extent from their tags, copied out of the (wrapping) data memory
    uint8_t copy[0x400 * 16];
    uint32_t n = 0;
    while (n < 0x400)
    {
        const uint8_t* q = mem + ((qaddr + n) & 0x3FF) * 16;
        uint64_t tag;
        memcpy(&tag, q, 8);
        const uint32_t nloop = uint32_t(tag & 0x7FFF), flg = uint32_t((tag >> 58) & 3);
        uint32_t nreg = uint32_t((tag >> 60) & 0xF);
        if (nreg == 0)
            nreg = 16;
        const uint32_t body = flg == 0 ? nloop * nreg : flg == 1 ? (nloop * nreg + 1) / 2 : nloop;
        const bool eop = (tag >> 15) & 1;
        for (uint32_t k = 0; k <= body && n < 0x400; k++, n++)
            memcpy(copy + size_t(n) * 16, mem + ((qaddr + n) & 0x3FF) * 16, 16);
        if (eop)
            break;
    }
    Queue(kRecPath1, copy, n);
}
// The DMA side's own walk of PATH3's GIFtags, the way GifData steps through them: whether a
// transfer carries IMAGE data (a local-memory upload) is known here at once, where counting the
// GS thread's uploads meant waiting for it to catch up (src/hal/dmac.cpp, a stalled VIF1).
GifState g_path3Scan;
uint64_t g_path3Images = 0;
void ScanPath3(GifState& s, const uint8_t* q, uint32_t qwc)
{
    const uint8_t* end = q + size_t(qwc) * 16;
    while (q < end)
    {
        if (!s.inPacket)
        {
            uint64_t tag;
            memcpy(&tag, q, 8);
            q += 16;
            s.nloop = uint32_t(tag & 0x7FFF);
            s.flg = uint32_t((tag >> 58) & 3);
            s.nreg = uint32_t((tag >> 60) & 0xF);
            if (s.nreg == 0)
                s.nreg = 16;
            s.loop = 0;
            s.reg = 0;
            s.inPacket = s.nloop != 0;
            if (s.flg == 2 || s.flg == 3)
                s.nreg = 1;
            continue;
        }
        switch (s.flg)
        {
        case 0:
            q += 16;
            if (++s.reg == s.nreg)
                s.reg = 0, s.loop++;
            break;
        case 1:
            for (int half = 0; half < 2 && s.loop < s.nloop; half++)
                if (++s.reg == s.nreg)
                    s.reg = 0, s.loop++;
            q += 16;
            break;
        default:
        {
            const uint32_t n = std::min<uint32_t>(s.nloop - s.loop, uint32_t((end - q) / 16));
            g_path3Images++;
            q += size_t(n) * 16;
            s.loop += n;
            break;
        }
        }
        if (s.loop >= s.nloop)
            s.inPacket = false;
    }
}
void GifPath3(const uint8_t* data, uint32_t qwc)
{
    ScanPath3(g_path3Scan, data, qwc);
    Queue(kRecPath3, data, qwc);
}
uint64_t GifPath3Images() { return g_path3Images; }
void GsEndFrame()
{
    const volatile uint64_t* priv = reinterpret_cast<const volatile uint64_t*>(uintptr_t(0x12000000));
    // PMODE, SMODE2, DISPFB2, DISPLAY2 now; the frame closes after the data queued before it
    const uint64_t regs[4] = { priv[0], priv[0x20 / 8], priv[0x90 / 8], priv[0xA0 / 8] };
    Queue(kRecEndFrame, reinterpret_cast<const uint8_t*>(regs), 2, false);
}
void GsDrain()
{
    // GT4_PROF: how often the DMA side waits for the GS thread to catch up, and for how long
    static const bool prof = getenv("GT4_PROF") != nullptr;
    LARGE_INTEGER a = {}, b, f;
    if (prof)
        QueryPerformanceCounter(&a);
    std::unique_lock lock(g_gsq.m);
    g_gsq.idle.wait(lock, [] { return g_gsq.buf.empty() && !g_gsq.busy; });
    if (prof)
    {
        static LONGLONG waited = 0;
        static unsigned calls = 0;
        static ULONGLONG next = GetTickCount64() + 5000;
        QueryPerformanceCounter(&b);
        waited += b.QuadPart - a.QuadPart, calls++;
        if (GetTickCount64() >= next)
        {
            QueryPerformanceFrequency(&f);
            Log("gsdrain: %u drains, %.0f ms waiting on the GS thread over 5 s", calls, waited * 1000.0 / f.QuadPart);
            waited = 0, calls = 0;
            next += 5000;
        }
    }
}
void Vif1Data(const uint8_t* data, uint32_t qwc) { VifWords(reinterpret_cast<const uint32_t*>(data), qwc * 4); }
void Vif1Tag(const uint8_t* upper) { VifWords(reinterpret_cast<const uint32_t*>(upper), 2); }
}
