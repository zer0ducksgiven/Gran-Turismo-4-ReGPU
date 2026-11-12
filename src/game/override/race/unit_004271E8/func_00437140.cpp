#include "types.h"

struct Obj {
    char pad[0x110C];
    s32 unk110C;
};

extern char D_00846368[];

extern "C" int func_0057B1A8(void *arg0, s32 arg1);

extern "C" int func_00437140(struct Obj *arg0) {
    return func_0057B1A8(D_00846368, arg0->unk110C);
}
