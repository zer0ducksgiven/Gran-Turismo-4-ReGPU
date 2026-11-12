#include "types.h"

extern "C" s32 RaceEventQueue__check(s32 arg0, int, int, int);

extern "C" s32 func_005FBB80(s32 arg0, int gt4_p1 = 0, int gt4_p2 = 0, int gt4_p3 = 0) {
    return RaceEventQueue__check(arg0 + 0xF4, gt4_p1, gt4_p2, gt4_p3);
}
