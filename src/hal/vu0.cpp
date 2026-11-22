// VIF0: the DMA path into VU0 (channel 0). GT4 uploads VU0's micro programs (MPG) and data
// (UNPACK) through it; the programs are then run from the EE with vcallms (the recompiled code
// calls gt4_vu0_callms). VU0's micro and data memory are the mapped guest memory at 0x11000000
// (micro, 4 KB) and 0x11004000 (data, 4 KB), so direct EE accesses see the same bytes.
#include "hal/vu0.h"

#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "hal/memory.h"
#include "host/log.h"

namespace hal
{
namespace
{
constexpr uint32_t kVu0Micro = 0x11000000, kVu0Data = 0x11004000, kVu0Size = 0x1000;

struct Vif0Regs
{
    uint32_t cl = 1, wl = 1, mode = 0, mask = 0;
    uint32_t row[4] = {}, col[4] = {};
} g_v;

uint32_t PayloadWords(uint32_t code)
{
    const uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF;
    if (cmd == 0x20) return 1;
    if (cmd == 0x30 || cmd == 0x31) return 4;
    if (cmd == 0x4A) return (num ? num : 256) * 2;
    if (cmd >= 0x60)
    {
        const uint32_t vn = cmd >> 2 & 3, vl = cmd & 3, n = num ? num : 256;
        const uint32_t cl = g_v.cl, wl = g_v.wl ? g_v.wl : 1;
        const uint32_t data = wl <= cl ? n : (n / wl) * cl + (n % wl < cl ? n % wl : cl);
        const uint32_t bits = vn == 3 && vl == 3 ? 16 : (32u >> vl) * (vn + 1);
        return (data * bits + 31) / 32;
    }
    return 0;
}

// Only the straight forms GT4 is seen to use; anything else is logged once and skipped.
void Unpack(uint32_t code, const uint32_t* p)
{
    const uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF ? code >> 16 & 0xFF : 256;
    const uint32_t addr = (code & 0x3FF) * 16;
    const bool masked = cmd & 0x10;
    if ((cmd & 0xF) == 0xC && !masked && g_v.cl == g_v.wl && g_v.mode == 0) // V4-32, plain copy
    {
        for (uint32_t k = 0; k < num; k++)
            memcpy(Ptr(kVu0Data + ((addr + k * 16) & (kVu0Size - 1))), p + k * 4, 16);
        return;
    }
    static uint32_t warned = 0;
    if (warned != cmd)
    {
        warned = cmd;
        Log("vif0: UNPACK %02X (cl %u wl %u mode %u) not implemented", cmd, g_v.cl, g_v.wl, g_v.mode);
    }
}

void DumpMicro()
{
    // GT4_VU0_DUMP=path: write VU0 micro memory there after each upload (tools/vu1_translate.py
    // translates it ahead of time into src/hal/vu0_gen.cpp)
    const char* path = getenv("GT4_VU0_DUMP");
    if (!path)
        return;
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD n = 0;
    WriteFile(f, Ptr(kVu0Micro), kVu0Size, &n, nullptr);
    CloseHandle(f);
}
}

namespace
{
Vu1 g_vu0 = [] {
    Vu1 v;
    v.vf[0].f[3] = 1.0f; // vf0 = (0, 0, 0, 1)
    v.mem = Ptr(kVu0Data);
    return v;
}();
}

Vu1& Vu0() { return g_vu0; }

void Vu0CallMs(uint32_t pc)
{
    Vu1& v = g_vu0;
    v.mem = Ptr(kVu0Data);
    VuRebase(v);
    Vu0Exec(v, pc & (kVu0Size - 1));
    v.q = v.qNew; // the EE reads Q after the program: every divide has landed
    v.vf[0].f[0] = v.vf[0].f[1] = v.vf[0].f[2] = 0.0f;
    v.vf[0].f[3] = 1.0f;
}

void Vif0Data(const uint8_t* data, uint32_t qwc)
{
    const uint32_t* w = reinterpret_cast<const uint32_t*>(data);
    const uint32_t n = qwc * 4;
    for (uint32_t i = 0; i < n;)
    {
        const uint32_t code = w[i++];
        const uint32_t cmd = code >> 24 & 0x7F, imm = code & 0xFFFF;
        const uint32_t len = PayloadWords(code);
        if (i + len > n)
            break; // a command split across transfers: not seen from GT4
        const uint32_t* p = w + i;
        switch (cmd)
        {
        case 0x00: case 0x07: case 0x10: case 0x11: case 0x13: break; // NOP, MARK, FLUSHE, FLUSH, FLUSHA
        case 0x01: g_v.cl = imm & 0xFF; g_v.wl = imm >> 8 & 0xFF; break;
        case 0x05: g_v.mode = imm & 3; break;
        case 0x14: case 0x15: Vu0CallMs(imm * 8); break; // MSCAL, MSCALF
        case 0x20: g_v.mask = p[0]; break;
        case 0x30: memcpy(g_v.row, p, 16); break;
        case 0x31: memcpy(g_v.col, p, 16); break;
        case 0x4A:
        {
            const uint32_t count = code >> 16 & 0xFF ? code >> 16 & 0xFF : 256;
            for (uint32_t k = 0; k < count; k++)
                memcpy(Ptr(kVu0Micro + ((imm + k) * 8 & (kVu0Size - 1))), p + k * 2, 8);
            Log("vif0: MPG %u pairs at %04X", count, imm * 8);
            DumpMicro();
            break;
        }
        default:
            if (cmd >= 0x60)
                Unpack(code, p);
            else
            {
                static uint32_t warned = 0;
                if (warned != cmd)
                {
                    warned = cmd;
                    Log("vif0: command %02X not handled", cmd);
                }
            }
        }
        i += len;
    }
}
}

// The recompiled EE code (src/game/runtime/recomp_gen.c) reaches VU0 through these.
extern "C" hal::Vu1* gt4_vu0 = &hal::Vu0();
extern "C" void gt4_vu0_callms(unsigned pc) { hal::Vu0CallMs(pc); }

// The C side (src/game/runtime/gt4_vu0.h, tools/gen_recomp.py header) reads hal::Vu1 through struct
// gt4_vu0_regs { vf[32][4]; acc[4]; vi[16]; q, qnew, i }: the offsets must match.
#include <cstddef>
static_assert(sizeof(hal::Vf) == 16, "gt4_vu0_regs vf row is 4 floats");
static_assert(offsetof(hal::Vu1, vf) == 0, "gt4_vu0_regs.vf");
static_assert(offsetof(hal::Vu1, acc) == 512, "gt4_vu0_regs.acc");
static_assert(offsetof(hal::Vu1, vi) == 528, "gt4_vu0_regs.vi");
static_assert(offsetof(hal::Vu1, q) == 560, "gt4_vu0_regs.q");
static_assert(offsetof(hal::Vu1, qNew) == 564, "gt4_vu0_regs.qnew");
static_assert(offsetof(hal::Vu1, i) == 568, "gt4_vu0_regs.i");
