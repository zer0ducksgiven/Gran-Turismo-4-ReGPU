#include "types.h"

extern "C" s32 func_005043F0(s32 arg0, int, int);

extern "C" s32 func_0060F938(s32 arg0, int gt4_p1 = 0, int gt4_p2 = 0) {
    return func_005043F0(arg0 + 0xC, gt4_p1, gt4_p2);
}
