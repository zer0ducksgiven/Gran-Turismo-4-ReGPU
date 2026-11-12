#include "types.h"

extern "C" s32 Pitmen__isHandCameraPeriod(s32 arg0, int);

extern "C" s32 RacePS2Base__isPitHandCameraPeriod(s32 arg0, int gt4_p1 = 0) {
    return Pitmen__isHandCameraPeriod(arg0 + 0x3628, gt4_p1) != 0;
}
