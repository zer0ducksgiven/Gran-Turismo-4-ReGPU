#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void func_00409A48(s32 arg0, void *arg1, s32 arg2, f32 x, f32 y, f32 z);

extern "C" void func_00409B48(s32 arg0, s32 arg1, f32 x, f32 y, f32 z) {
    s32 local[16];
    func_00409A48(arg0, local, arg1, x, y, z);
}
