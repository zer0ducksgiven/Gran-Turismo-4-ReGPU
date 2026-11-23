/* GT4 port: tail call of func_0042B440 (the same float-ordering wrapper as func_0042C300).
 * MIPS 0042C328: a0..a3 (motion, ia, ib, target) pass through untouched; f12 = sa and f13 = sb are both the
 * first float argument, f14 = blend = the second float argument. */
#include "types.h"

extern "C" int func_0042B440__gt4ford(s32, s32, float, s32, float, float, s32) __asm__("_func_0042B440"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline int func_0042B440(s32 gt4_f0, s32 gt4_f1, f32 gt4_f2, f32 gt4_f3, f32 gt4_f4, s32 gt4_f5, s32 gt4_f6) { return func_0042B440__gt4ford(gt4_f0, gt4_f1, gt4_f2, gt4_f5, gt4_f3, gt4_f4, gt4_f6); }

extern "C" int func_0042C328(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 fparg0, f32 fparg1) {
    return func_0042B440(arg0, arg1, fparg0, fparg0, fparg1, arg2, arg3);
}
