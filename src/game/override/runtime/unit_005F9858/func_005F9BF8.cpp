#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void RaceMessageDisplay__show(s32 arg0, f32 fparg0, f32 fparg1);

extern "C" void func_005F9BF8(s32 arg0, f32 fparg0, f32 fparg1) {
    RaceMessageDisplay__show(arg0 + 0x3C, fparg0, fparg1);
}
