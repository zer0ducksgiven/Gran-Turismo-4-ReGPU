/* GT4 port: func_0042B440 returns an int in $v0 (0042C2BC li v0,1) and never sets $f0; func_0042C300 and
 * func_0042C328 tail-jump to it. Declared float, every caller popped an empty x87 register (NaN, and the
 * stack depth off by one). tools/check_int_returns.py */
#include "types.h"

extern "C" int func_0042B440__gt4ford(s32, s32, float, s32, float, float, s32) __asm__("_func_0042B440"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline int func_0042B440(s32 gt4_f0, s32 gt4_f1, f32 gt4_f2, f32 gt4_f3, f32 gt4_f4, s32 gt4_f5, s32 gt4_f6) { return func_0042B440__gt4ford(gt4_f0, gt4_f1, gt4_f2, gt4_f5, gt4_f3, gt4_f4, gt4_f6); }

extern "C" int func_0042C300(s32 arg0, s32 arg1, f32 arg2, s32 arg3) {
    f32 z = 0.0f;
    return func_0042B440(arg0, arg1, arg2, z, z, 0, arg3);
}
