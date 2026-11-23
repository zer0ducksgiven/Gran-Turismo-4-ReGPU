#include "types.h"

struct Obj {
    char pad[0x590];
    f32 unk590;
};

extern "C" s32 func_00343CF8(Obj *arg0, f32 value); /* MIPS: tail-jump with f12 untouched = our float parameter */

extern "C" s32 func_00343D60(Obj *arg0, f32 fparg0) {
    arg0->unk590 = fparg0;
    return func_00343CF8(arg0, fparg0);
}
