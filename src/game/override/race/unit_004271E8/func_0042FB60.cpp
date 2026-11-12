#include "types.h"

extern char D_00845C40[];

struct Obj {
    char pad[4];
    s32 unk4;
};

extern "C" int func_0057B1A8(void *arg0, s32 arg1);

extern "C" int func_0042FB60(struct Obj *arg0) {
    return func_0057B1A8(D_00845C40, arg0->unk4);
}
