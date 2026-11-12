#include "types.h"

struct Obj {
    char pad0[0xAC];
    s32 unkAC;
};

extern "C" s32 func_004AE9E8(s32 arg0, int);

extern "C" s32 func_004B0A38(Obj *arg0, int gt4_p1 = 0) {
    return func_004AE9E8(arg0->unkAC, gt4_p1);
}
