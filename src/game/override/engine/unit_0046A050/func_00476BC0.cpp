#include "types.h"
/* GT4 port: a0 (the value) passes through untouched to the setter on the EE; the decomp's call
   dropped it, so the setter wrote the float through whatever was on the stack */
extern "C" void func_00476B78(void *self, f32 arg0);
extern "C" void func_00476BC0(void *arg0, s32 arg1) {
    func_00476B78(arg0, (f32)arg1);
}
