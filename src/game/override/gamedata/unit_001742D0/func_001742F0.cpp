#include "types.h"

extern "C" void func_002289F8(void *arg0, f32 fparg0); // MIPS: a0 = *arg0, f12 left untouched (pass-through)

extern "C" void func_001742F0(s32 *arg0, f32 fparg0) { // MIPS: f12 passes through to func_002289F8 (used as a callback; f12 is whatever the invoker left)
    if (arg0 != 0) {
        func_002289F8((void *)*arg0, fparg0);
    }
}
