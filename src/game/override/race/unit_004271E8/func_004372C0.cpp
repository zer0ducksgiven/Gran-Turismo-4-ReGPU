#include "types.h"

struct Obj {
    char pad[0x113C];
    s32 unk113C;
};

extern char D_00846380[];

extern "C" int func_0057B1A8(void *arg0, s32 arg1);

extern "C" int func_004372C0(struct Obj *arg0) {
    return func_0057B1A8(D_00846380, arg0->unk113C);
}
