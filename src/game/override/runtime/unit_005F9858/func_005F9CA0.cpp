#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void RaceEventDisplay__addEvent(s32 arg0, int, f32, f32, f32, f32);

extern "C" void func_005F9CA0(s32 arg0, int gt4_p1, f32 delta, f32 value, f32 a, f32 b) {
    RaceEventDisplay__addEvent(arg0 + 0x18C, gt4_p1, delta, value, a, b);
}
