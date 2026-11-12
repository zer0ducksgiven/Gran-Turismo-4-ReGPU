// func_00556F30: resets a device's geometry state. It copies the default point doubles from the
// constant block at 0x006C8780 into the object, zeroes the six per-slot words at 0x268, sets the
// six per-slot doubles at 0x1A8 and at 0x1D8 to -68.0, and marks it ready (0x280 = 1).
#include <stdint.h>

#define Q(o) (*(uint64_t *)(p + (o)))

void dev_reset(uint8_t *p) __asm__("_func_00556F30");
void dev_reset(uint8_t *p)
{
    const uint64_t *k = (const uint64_t *)(uintptr_t)0x006C8780;
    uint64_t k0 = k[0], k1 = k[1], k2 = k[2], k3 = k[3], k4 = k[4], k5 = k[5], k6 = k[6];
    uint64_t k7 = k[7], k8 = k[8], k9 = k[9], k10 = k[10], k11 = k[11], k12 = k[12];
    Q(0x1A0) = 0;
    Q(0x128) = 0;
    Q(0x140) = 0;
    Q(0xF8) = k1;
    Q(0x110) = k1;
    Q(0x98) = k1;
    Q(0xB0) = k1;
    Q(0xC8) = k1;
    Q(0xE0) = k1;
    Q(0xB8) = k4;
    Q(0xD0) = k3;
    Q(0xE8) = k2;
    Q(0x148) = k12;
    Q(0x160) = k11;
    Q(0x178) = k10;
    Q(0x198) = k7;
    Q(0x120) = k6;
    Q(0x138) = k5;
    Q(0x150) = k9;
    Q(0x168) = k0;
    Q(0x180) = k8;
    Q(0x100) = k2;
    Q(0x88) = k3;
    Q(0xA0) = k4;
    Q(0x108) = k5;
    Q(0x90) = k6;
    Q(0xA8) = k7;
    Q(0xC0) = k8;
    Q(0xD8) = k0;
    Q(0xF0) = k9;
    Q(0x190) = k10;
    Q(0x118) = k11;
    Q(0x130) = k12;
    Q(0x158) = 0;
    Q(0x170) = 0;
    Q(0x188) = 0;
    for (int i = 0; i < 6; i++)
    {
        Q(0x1A8 + i * 8) = 0xC051000000000000ull; // -68.0
        Q(0x1D8 + i * 8) = 0xC051000000000000ull;
        *(uint32_t *)(p + 0x268 + i * 4) = 0;
    }
    *(uint32_t *)(p + 0x280) = 1;
}
