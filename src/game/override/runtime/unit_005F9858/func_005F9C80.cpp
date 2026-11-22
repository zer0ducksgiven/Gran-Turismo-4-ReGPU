#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void RaceEventDisplay__clear(s32 arg0, f32 fparg0);

extern "C" void func_005F9C80(s32 arg0, f32 fparg0) {
    RaceEventDisplay__clear(arg0 + 0x18C, fparg0);
}
