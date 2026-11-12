#include "types.h"

struct Obj {
    char pad[0x10];
    u8 unk10;
};

extern char D_00846328[];

extern "C" int func_0057B1A8(void *arg0, u8 arg1);

extern "C" int func_00436810(struct Obj *arg0) {
    return func_0057B1A8(D_00846328, arg0->unk10);
}
