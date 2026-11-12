#include "types.h"

struct Obj {
    char pad0[0x1E4];
    s32 unk1E4;
};

extern "C" s32 func_00449CD8(s32 arg0, int);

extern "C" s32 func_00603448(Obj *arg0, int gt4_p1 = 0) {
    return func_00449CD8(arg0->unk1E4, gt4_p1);
}
