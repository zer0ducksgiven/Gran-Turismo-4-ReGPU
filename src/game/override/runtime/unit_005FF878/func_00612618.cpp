#include "types.h"

struct Obj {
    char pad[0xC4];
    s32 unkC4;
};

extern "C" s32 func_0055EF50(s32 arg0, int);

extern "C" s32 func_00612618(Obj *arg0, int gt4_p1 = 0) {
    return func_0055EF50(arg0->unkC4, gt4_p1);
}
