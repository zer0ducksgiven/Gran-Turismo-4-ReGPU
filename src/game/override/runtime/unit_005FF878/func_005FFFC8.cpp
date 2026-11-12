#include "types.h"

extern "C" s32 AutomobileControlRecord__Manager__load(s32 arg0, int, int);

extern "C" s32 func_005FFFC8(s32 arg0, int gt4_p1 = 0, int gt4_p2 = 0) {
    return AutomobileControlRecord__Manager__load(arg0 + 0xD4, gt4_p1, gt4_p2);
}
