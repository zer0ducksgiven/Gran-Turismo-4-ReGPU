// The sound driver's RPC server, natively: pdispu2.irx's 'SPUP' (0x53505550).
//
// GT4's sound engine runs on the EE (SDDRV: voice allocation, envelopes, banks); every frame its
// flush (func_0055DF70) sends the changed SPU2 registers to the IOP in one 0x3B8-byte block (SPUP
// function 4), which pdispu2 hands to libsd. Here the block goes straight into the native SPU2
// (src/hal/spu2.h). Sample data reaches sound RAM through the stream server ('STRP' function 5,
// src/hal/iop_cdvd.cpp).
//
// Block, per core at +0 and +0x1D0 (pdispu2 0x1188-0x16C8):
//   +0x00 u32 core dirty: 0x2 EVOL, 0x4 AVOL, 0x8 BVOL, 0x10 PMON, 0x20 NON, 0x40 VMIXL, 0x80 VMIXEL,
//         0x100 VMIXR, 0x200 VMIXER, 0x400 MMIX, 0x800 KON, 0x1000 KOFF, 0x2000 noise clock
//   +0x04 u32 voice dirty mask
//   +0x08 + 16 * voice: { u16 flags, pitch, volL, volR; u32 ssa; u16 adsr1, adsr2 }
//         flags: 1 pitch, 2 volL, 4 volR, 8 SSA (new notes only), 0x10 ADSR1, 0x20 ADSR2, 0x40 new note
//         (silenced, keyed on, then given the record's volumes)
//   +0x18C u16 EVOLL, EVOLR, AVOLL, AVOLR, BVOLL, BVOLR
//   +0x198 u32 PMON, NON, VMIXL, VMIXEL, VMIXR, VMIXER; +0x1B0 u16 MMIX
//   +0x1B4 u32 KON, +0x1B8 u32 KOFF, +0x1BC u16 noise clock, +0x1C0 effect attributes
// Reply (function 3 and 4): per core { u32 ENDX, u16 ENVX[24] } (0x34 bytes); the EE reads ENVX to
// know which voices have finished.
#include <cstring>

#include "hal/engine_synth.h"
#include "hal/iop.h"
#include "hal/spu2.h"
#include "host/log.h"

namespace
{
using namespace hal::spu2;

template <class T>
T At(const uint8_t* p, uint32_t off)
{
    T v;
    memcpy(&v, p + off, sizeof v);
    return v;
}

// In pdispu2's order (0x1188-0x16C8): key off, effect, voice and core registers, key on, then the
// volumes of the voices keyed on muted (flag 0x40: volumes 0 until after the key on).
void ApplyCore(const uint8_t* b, uint16_t core)
{
    const uint32_t dirty = At<uint32_t>(b, 0), voices = At<uint32_t>(b, 4);
    const uint32_t kon = (dirty & 0x800) ? At<uint32_t>(b, 0x1B4) : 0, koff = (dirty & 0x1000) ? At<uint32_t>(b, 0x1B8) : 0;
    if (koff & ~kon)
        SetSwitch(core | S_KOFF, koff & ~kon);
    // effect { update, enable, clear work area, mode, depthL, depthR, delay, feedback, u32 EEA }
    if (b[0x1C0])
    {
        SetCoreAttr(core | C_EFFECT_ENABLE, 0);
        SetAddr(core | A_EEA, At<uint32_t>(b, 0x1CC));
        SetEffect(core, b[0x1C3], int16_t(At<uint16_t>(b, 0x1C4)), int16_t(At<uint16_t>(b, 0x1C6)), At<uint16_t>(b, 0x1C8), At<uint16_t>(b, 0x1CA), b[0x1C2] != 0);
        SetCoreAttr(core | C_EFFECT_ENABLE, b[0x1C1]);
        static int logged;
        if (logged++ < 8)
            Log("spup: core %u effect enable %u mode %u depth %04X/%04X delay %u feedback %u", core, b[0x1C1], b[0x1C3], At<uint16_t>(b, 0x1C4),
                At<uint16_t>(b, 0x1C6), At<uint16_t>(b, 0x1C8), At<uint16_t>(b, 0x1CA));
    }
    uint32_t restore = 0;
    for (uint16_t i = 0; i < 24; i++)
    {
        if (!(voices & (1u << i)))
            continue;
        const uint8_t* e = b + 8 + 16 * i;
        const uint16_t flags = At<uint16_t>(e, 0), v = uint16_t(core | kVoice(i));
        // pdispu2 0x132C: a 0x40 voice (a new note) is silenced and gets its start address; any
        // other takes its volumes (with the pitch zeroed first when both change)
        if (flags & 0x40)
        {
            SetParam(v | VP_VOLL, 0), SetParam(v | VP_VOLR, 0), restore |= 1u << i;
            if (flags & 8)
                SetAddr(v | VA_SSA, At<uint32_t>(e, 8));
        }
        else
        {
            if ((flags & 1) && (flags & 6))
                SetParam(v | VP_PITCH, 0);
            if (flags & 2)
                SetParam(v | VP_VOLL, At<uint16_t>(e, 4));
            if (flags & 4)
                SetParam(v | VP_VOLR, At<uint16_t>(e, 6));
        }
        if (flags & 1)
            SetParam(v | VP_PITCH, At<uint16_t>(e, 2));
        if (flags & 0x10)
            SetParam(v | VP_ADSR1, At<uint16_t>(e, 12));
        if (flags & 0x20)
            SetParam(v | VP_ADSR2, At<uint16_t>(e, 14));
    }
    if (dirty & 0x2)
        SetParam(core | P_EVOLL, At<uint16_t>(b, 0x18C)), SetParam(core | P_EVOLR, At<uint16_t>(b, 0x18E));
    if (dirty & 0x4)
        SetParam(core | P_AVOLL, At<uint16_t>(b, 0x190)), SetParam(core | P_AVOLR, At<uint16_t>(b, 0x192));
    if (dirty & 0x8)
        SetParam(core | P_BVOLL, At<uint16_t>(b, 0x194)), SetParam(core | P_BVOLR, At<uint16_t>(b, 0x196));
    static const uint16_t kMasks[6] = { S_PMON, S_NON, S_VMIXL, S_VMIXEL, S_VMIXR, S_VMIXER };
    for (int m = 0; m < 6; m++)
        if (dirty & (0x10u << m))
            SetSwitch(core | kMasks[m], At<uint32_t>(b, 0x198 + 4 * m));
    if (dirty & 0x400)
        SetParam(core | P_MMIX, At<uint16_t>(b, 0x1B0));
    if (dirty & 0x2000)
        SetCoreAttr(core | C_NOISE_CLK, At<uint16_t>(b, 0x1BC));
    if (kon)
        SetSwitch(core | S_KON, kon);
    for (uint16_t i = 0; i < 24; i++)
        if (restore & (1u << i))
        {
            const uint8_t* e = b + 8 + 16 * i;
            const uint16_t v = uint16_t(core | kVoice(i));
            SetParam(v | VP_VOLL, At<uint16_t>(e, 4)), SetParam(v | VP_VOLR, At<uint16_t>(e, 6));
        }
}
void Status(void* recv, uint32_t rsize)
{
    uint8_t out[0x68]{};
    for (uint16_t c = 0; c < 2; c++)
    {
        const uint32_t endx = GetSwitch(c | S_ENDX);
        memcpy(out + c * 0x34, &endx, 4);
        for (uint16_t i = 0; i < 24; i++)
        {
            const uint16_t env = GetParam(uint16_t(c | kVoice(i) | VP_ENVX));
            memcpy(out + c * 0x34 + 4 + 2 * i, &env, 2);
        }
    }
    memset(recv, 0, rsize);
    memcpy(recv, out, rsize < sizeof out ? rsize : sizeof out);
}

int Spup(uint32_t fno, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    static bool init = false;
    if (!init) // pdispu2's hardware setup (0x1FA0): master and effect volumes up, every voice to the dry mix
    {
        init = true;
        for (uint16_t c = 0; c < 2; c++)
        {
            SetParam(c | P_MVOLL, 0x3FFF), SetParam(c | P_MVOLR, 0x3FFF);
            SetParam(c | P_EVOLL, 0x7FFF), SetParam(c | P_EVOLR, 0x7FFF);
            SetParam(c | P_MMIX, c ? 0xFCC : 0xFC0);
            SetSwitch(c | S_VMIXL, 0xFFFFFF), SetSwitch(c | S_VMIXR, 0xFFFFFF);
            SetAddr(c | A_EEA, c ? 0x1FFFFF : 0x1DFFFF);
        }
        SetParam(1 | P_AVOLL, 0x7FFF), SetParam(1 | P_AVOLR, 0x7FFF);
    }
    if (fno == 4 && send && ssize >= 0x3A0)
    {
        const auto* b = static_cast<const uint8_t*>(send);
        uint32_t notes[2]; // the voices that start a note now
        for (int c = 0; c < 2; c++)
            notes[c] = (At<uint32_t>(b, 0x1D0 * c) & 0x800) ? At<uint32_t>(b, 0x1D0 * c + 0x1B4) : 0;
        hal::EngineVoicesStep(notes);
        for (uint16_t c = 0; c < 2; c++)
            ApplyCore(b + c * 0x1D0, c);
    }
    else if (fno != 3 && fno != 5)
        LOG_ONCE("spup: function %u (send %u, recv %u) ignored", fno, ssize, rsize);
    if (recv && rsize)
    {
        if (fno == 3 || fno == 4)
            Status(recv, rsize);
        else
            memset(recv, 0, rsize);
    }
    return 0;
}

}

void hal::SoundInit()
{
    RegisterRpcServer(0x53505550, Spup);
}
