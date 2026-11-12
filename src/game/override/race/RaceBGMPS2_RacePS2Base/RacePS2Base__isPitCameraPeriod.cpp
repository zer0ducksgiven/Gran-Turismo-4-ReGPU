#include "types.h"

extern "C" s32 Pitmen__isPitCameraPeriod(s32 arg0, int);

extern "C" s32 RacePS2Base__isPitCameraPeriod(s32 arg0, int gt4_p1 = 0) {
    return Pitmen__isPitCameraPeriod(arg0 + 0x3628, gt4_p1) != 0;
}
