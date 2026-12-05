// lgdev.irx natively: Logitech's PS2 wheel driver (liblgdev 1.11.036, "PDI branch"), RPC server
// 0x046D046D (0x046D is Logitech's USB vendor id). See docs/WHEELS.md.
//
// GT4's EE side (third_party/gt4-decomp/src/libstream/unit_005547E8, func_00560AC0..00561D10) sends
// every call in one 0x240-byte buffer, answered in place: +0 the result (0, or 0x8000000n), +4 a USB
// slot, +8 a device handle, +0x18 an effect id, +0x58/+0x5C a property and its value, +0x60 the read
// format, +0x70 the data (a 24-byte device info or position record, a 0x3C-byte effect descriptor).
//
// The PC's wheel (src/host/wheel.cpp, any brand) is presented as one Driving Force Pro (046D:C298):
// GT4 then uses its DFP path, 900 degrees of lock with separate pedals. With no wheel there is no device,
// as on a PS2 with nothing in its USB ports.
#include <algorithm>
#include <cstdint>
#include <cstring>

#include "hal/iop.h"
#include "host/log.h"
#include "host/wheel.h"

namespace
{
constexpr uint32_t kOk = 0, kFail = 0x80000000u, kBadArg = 0x80000004u, kNoDevice = 0x80000006u;
constexpr uint32_t kDfp = 0x046DC298; // property 0x10005: vendor and product
constexpr int kMaxEffects = 32;
bool g_open = false;
bool g_effectUsed[kMaxEffects];

uint32_t& W(uint8_t* b, uint32_t off) { return *reinterpret_cast<uint32_t*>(b + off); }

// the position record lgdev.irx keeps (its USB report converted, func_00005210 there): +0 u16 0 for
// a fresh sample (1 a repeat, 0xFF no device), +2.. eight 16-bit axes (signed ones -32767..32767,
// pedals 0..65535), +0x12 the hat, +0x14 the buttons. GT4 reads axis 0 (the wheel), 1 (the pedals
// combined, as a GT Force has them), 6 and 7 (accelerator and brake), the hat and the buttons.
void Position(uint8_t* rec)
{
    WheelInput in;
    std::memset(rec, 0, 24);
    if (!WheelRead(in))
    {
        rec[0] = 0xFF;
        return;
    }
    auto axis = [&](int n, uint16_t v) { std::memcpy(rec + 2 + 2 * n, &v, 2); };
    axis(0, uint16_t(in.steer));
    axis(1, uint16_t(int16_t((int32_t(in.brake) - int32_t(in.throttle)) / 2)));
    axis(6, in.throttle);
    axis(7, in.brake);
    rec[0x12] = in.hat;
    std::memcpy(rec + 0x14, &in.buttons, 4);
}

int NewEffect()
{
    for (int i = 0; i < kMaxEffects; i++)
        if (!g_effectUsed[i])
            return g_effectUsed[i] = true, i;
    return -1;
}

bool ValidEffect(uint32_t id) { return id < uint32_t(kMaxEffects) && g_effectUsed[id]; }
} // namespace

namespace hal
{
int LgDevRpc(uint32_t fno, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    static uint32_t seen[32];
    if (fno < 32 && !seen[fno]++)
        Log("lgdev: function %u (send %u, recv %u)", fno, ssize, rsize);
    // the EE sends and receives the same buffer; answer in the receive one
    uint8_t* b = static_cast<uint8_t*>(recv ? recv : send);
    if (!b || (recv ? rsize : ssize) < 0x70 + 0x3C)
        return 0;
    if (recv && send && recv != send)
        std::memcpy(recv, send, std::min(ssize, rsize));
    uint32_t& result = W(b, 0);
    result = kOk;
    switch (fno)
    {
    case 1: // device info for USB slot +4: +0xC (byte) 0 = GT4's first wheel
        if (W(b, 4) != 0 || !WheelPresent())
        {
            result = kNoDevice;
            break;
        }
        std::memset(b + 0x70, 0, 24);
        break;
    case 2: // open: the handle into +8
        if (W(b, 4) != 0 || !WheelPresent())
        {
            result = kNoDevice;
            break;
        }
        g_open = true;
        W(b, 8) = 0;
        Log("lgdev: the wheel is open, as a Driving Force Pro");
        break;
    case 3: // close
        g_open = false;
        break;
    case 4: // get property +0x58 into +0x5C
        W(b, 0x5C) = W(b, 0x58) == 0x10005 ? kDfp : 0;
        break;
    case 5: // set property +0x58 = +0x5C (GT4: 4 = 1, the DFP's 900 degree mode; 2 = 0)
        Log("lgdev: property %u set to %u", W(b, 0x58), W(b, 0x5C));
        break;
    case 6: // read the position (format +0x60) into +0x70
        if (!g_open)
        {
            result = kBadArg;
            break;
        }
        Position(b + 0x70);
        break;
    case 7: // download an effect: descriptor at +0x70, its id into +0x18
    {
        const int id = NewEffect();
        if (id < 0)
        {
            result = kFail | 3;
            break;
        }
        W(b, 0x18) = uint32_t(id);
        WheelEffectSet(id, b + 0x70);
        break;
    }
    case 0xD: // update effect +0x18 from +0x70
        if (!ValidEffect(W(b, 0x18)))
            result = kBadArg;
        else
            WheelEffectSet(int(W(b, 0x18)), b + 0x70);
        break;
    case 8: // play
    case 9: // stop
        if (!ValidEffect(W(b, 0x18)))
            result = kBadArg;
        else
            WheelEffectRun(int(W(b, 0x18)), fno == 8);
        break;
    case 0xA: // destroy
        if (ValidEffect(W(b, 0x18)))
            g_effectUsed[W(b, 0x18)] = false, WheelEffectDestroy(int(W(b, 0x18)));
        break;
    case 0xF:  // play n (+0x5C) effects, ids from +0x18
    case 0x10: // stop them
        for (uint32_t i = 0, n = W(b, 0x5C); i < n && i < 16; i++)
            if (ValidEffect(W(b, 0x18 + 4 * i)))
                WheelEffectRun(int(W(b, 0x18 + 4 * i)), fno == 0xF);
        break;
    case 0xC: // version: lgdev 1.11 build 36, which the EE side checks
        W(b, 4) = 0x010B2400;
        break;
    case 0x11: // a status snapshot (0x160 bytes at +0x70)
        std::memset(b + 0x70, 0, 0x160);
        break;
    default:
        result = kFail;
        break;
    }
    return 0;
}
} // namespace hal
