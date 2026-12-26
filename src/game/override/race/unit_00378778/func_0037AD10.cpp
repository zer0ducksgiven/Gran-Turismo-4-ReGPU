#include "types.h"

/* port: the change-view cycle (bumper, chase, bonnet) with the cockpit (runtime/cockpit.c) after the bonnet: Z-tune's
   feature "cockpits" */
static const s32 kViews[4] = { 0, 1, 6, 21 };

extern "C" int gt4_cockpits(void); /* src/hal/cockpit_seat.cpp */

extern "C" s32 func_0037AD10(s32 arg0, s32 arg1) {
    const s32 n = gt4_cockpits() ? 4 : 3;
    return kViews[(u32)(arg0 + arg1 + n) % (u32)n];
}
