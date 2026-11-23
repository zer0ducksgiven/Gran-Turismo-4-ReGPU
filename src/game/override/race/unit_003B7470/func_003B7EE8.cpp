#include "types.h"

extern "C" s32 func_004980A0(void *arg0, void *arg1, f32 arg2, f32 arg3); // MIPS: a0/a1 pass through, f12 = fparg0 * 2, f13 = 10.0

// MIPS: a0 (self) and a1 (vec) are not touched and go straight on to func_004980A0; f12 is the first float (caller passes 1.0f, then a second float that is unread)
extern "C" u32 func_003B7EE8(void *arg0, void *arg1, f32 fparg0) {
    return func_004980A0(arg0, arg1, fparg0 + fparg0, 10.0f) != 0;
}
