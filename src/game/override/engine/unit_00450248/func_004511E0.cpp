#include "types.h"

extern "C" void func_00451110(s32 arg0, void *arg1, f32 t);

/* port: f12 (the time step) passes through untouched to func_00451110; the decomp dropped it */
extern "C" void func_004511E0(s32 arg0, f32 t) {
    int sp[4];
    sp[0] = arg0;
    func_00451110(arg0, sp, t);
}
