#include "types.h"

struct Obj {
    char pad[0x1118];
    s32 unk1118;
};

extern "C" int func_0057B1A8(s32 arg0, s32 arg1);
extern char D_00846378[];

extern "C" int func_00437260(Obj *arg0) {
    return func_0057B1A8((s32)D_00846378, arg0->unk1118);
}
