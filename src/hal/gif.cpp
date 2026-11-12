// GIF and VIF1, natively: the paths that carry GS packets (docs/ARCHITECTURE.md, "Graphics").
//
// GIF PATH3 (DMA channel 2) carries GIF packets straight from memory; VIF1 (channel 1) carries
// VIFcodes, whose DIRECT/DIRECTHL payloads are GIF packets (PATH2) and whose UNPACK/MSCAL feed VU1
// (its microprograms are translated ahead of time, M4; until then they are counted and skipped).
// A GIF packet is a GIFtag and its data in PACKED, REGLIST or IMAGE form; each becomes GS register
// writes or a local-memory upload for the GS back end (src/hal/gs.cpp).
#include "hal/gif.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <map>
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
            GifData(g_path[1], reinterpret_cast<const uint8_t*>(w + i), n);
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
void GifPath1(const uint8_t* mem, uint32_t qaddr)
{
    GifState& s = g_path[0];
    s.inPacket = false;
    for (uint32_t n = 0; n < 0x400; n++, qaddr++)
    {
        GifData(s, mem + (qaddr & 0x3FF) * 16, 1);
        if (!s.inPacket && s.eop)
            return;
    }
}
void GifPath3(const uint8_t* data, uint32_t qwc) { GifData(g_path[2], data, qwc); }
void Vif1Data(const uint8_t* data, uint32_t qwc) { VifWords(reinterpret_cast<const uint32_t*>(data), qwc * 4); }
void Vif1Tag(const uint8_t* upper) { VifWords(reinterpret_cast<const uint32_t*>(upper), 2); }
}
