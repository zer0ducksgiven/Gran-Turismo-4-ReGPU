#include "types.h"

/* MIPS: a0/a1 (self, out) and f12..f14 (dt, x, y) pass through untouched, f15 = 1.0 */
extern "C" s32 func_003D3950(f32 fp12, f32 fp13, f32 fp14, f32 fp15, void *self, s32 *out);

extern "C" s32 func_003D3910(void *self, s32 *out, f32 arg0, f32 arg1, f32 arg2) { // MIPS: a0, a1, f12, f13, f14
    return func_003D3950(arg0, arg1, arg2, 1.0f, self, out);
}
