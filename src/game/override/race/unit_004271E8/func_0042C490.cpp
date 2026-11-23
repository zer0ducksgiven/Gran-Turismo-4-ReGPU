#include "types.h"

struct Obj {
    char pad0[4];
    s32 unk4;
};

extern "C" float func_0042D5D0(s32 arg0, s32 arg1, f32 lo, f32 hi);

// MIPS: tail-jump; a0 = unk4 + (arg1 << 5), a1 = arg2, f12/f13 untouched = our own two float parameters
extern "C" float func_0042C490(Obj *arg0, s32 arg1, s32 arg2, f32 lo, f32 hi) {
    return func_0042D5D0(arg0->unk4 + (arg1 << 5), arg2, lo, hi);
}
