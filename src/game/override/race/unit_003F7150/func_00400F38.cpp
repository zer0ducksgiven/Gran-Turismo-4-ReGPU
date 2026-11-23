#include "types.h"

extern "C" s32 func_00421768(void *p, f32 a, f32 b, f32 c, f32 d, f32 e, f32 f); // MIPS: a0 = p (pass-through), f12..f17 = 0, 0.7, 1, 1, 0, 1

extern "C" s32 func_00400F38(void *p) { // MIPS: tail call, a0 untouched and v0 returned
    return func_00421768(p, 0.0f, 0.7f, 1.0f, 1.0f, 0.0f, 1.0f);
}
