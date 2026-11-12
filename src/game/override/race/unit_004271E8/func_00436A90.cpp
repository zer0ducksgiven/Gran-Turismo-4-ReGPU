#include "types.h"

struct Obj {
    char pad[0x10F4];
    s32 unk10F4;
};

extern char D_00846348[];

extern "C" int func_0057B1A8(void *arg0, s32 arg1);

extern "C" int func_00436A90(struct Obj *arg0) {
    return func_0057B1A8(D_00846348, arg0->unk10F4);
}
