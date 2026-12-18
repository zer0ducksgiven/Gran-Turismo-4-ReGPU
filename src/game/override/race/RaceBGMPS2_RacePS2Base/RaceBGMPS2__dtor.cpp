#include "gt4/RaceBGMPS2.h"
typedef int s32;

extern void *RaceBGMPS2__vtable;
extern "C" void func_00547A88(float);
extern "C" void RaceBGMBase__dtor(void *, s32);
extern "C" void func_005C1628(void *);

extern "C" void RaceBGMPS2__dtor(struct RaceBGMPS2 *arg0, s32 arg1) {
    arg0->unk4 = &RaceBGMPS2__vtable;
    func_00547A88(1.0000000298f); /* MIPS: only f12=1.0f is set; a0 is stale */
    RaceBGMBase__dtor(arg0, 0x0);
    if ((arg1 & 0x1) != 0) {
        return func_005C1628(arg0);
    }
}
