#include "types.h"

struct Obj {
    char pad[8];
    s32 unk8;
};

extern char D_00845C40[];

extern "C" int func_0057B1A8(void *arg0, s32 arg1);

extern "C" int func_0042FB88(Obj *arg0) {
    return func_0057B1A8(D_00845C40, arg0->unk8);
}
