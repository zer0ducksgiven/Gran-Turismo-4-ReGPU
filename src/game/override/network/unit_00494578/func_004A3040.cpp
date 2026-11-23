#include "spr.h"
struct Regs { char pad[0x228]; int color; };
extern "C" int gt4_func_004AA0D0_after_2_ptrs(void *, void *, float, float, float, float, float);
// MIPS: reads only f12..f15 (a0/a1 are never read; 4AA0D0 overwrites them), f16 = 255
extern "C" void func_004A3040(float r, float g, float bl, float al) {
    Regs *p = (Regs *)spr_base();
    p->color = gt4_func_004AA0D0_after_2_ptrs(0, 0, r, g, bl, al, 255.0f);
}
