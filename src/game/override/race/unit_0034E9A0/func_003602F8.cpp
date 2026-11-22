#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void func_00360258(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 fparg0, f32 fparg1);

extern "C" void func_003602F8(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 fparg0, f32 fparg1) {
    func_00360258(arg0, arg1, 0xD, arg2, arg3, fparg0, fparg1);
}
