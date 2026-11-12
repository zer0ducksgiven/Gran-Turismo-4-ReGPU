#include "types.h"

struct Obj {
    char pad[0x11];
    u8 unk11;
};

extern char D_00846330[];

extern "C" int func_0057B1A8(void *arg0, u8 arg1);

extern "C" int func_00436870(struct Obj *arg0) {
    return func_0057B1A8(D_00846330, arg0->unk11);
}
