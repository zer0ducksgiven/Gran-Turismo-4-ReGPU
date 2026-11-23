#include "types.h"

extern "C" s32 func_003D3E40(void *arg0, f32 arg1, f32 arg2); // MIPS: tail call, a0 and f12 pass through, f13 = 1.0

extern "C" s32 func_003D3E00(void *arg0, f32 fparg0) { // MIPS: a0 and f12 are forwarded untouched
    return func_003D3E40(arg0, fparg0, 1.0f);
}
