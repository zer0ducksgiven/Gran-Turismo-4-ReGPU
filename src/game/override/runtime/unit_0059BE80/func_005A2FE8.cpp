#include "types.h"

extern "C" s32 memmove(s32 arg0, s32 arg1, int);

extern "C" s32 func_005A2FE8(s32 arg0, s32 arg1, int gt4_p2 = 0) {
    return memmove(arg1, arg0, gt4_p2);
}
