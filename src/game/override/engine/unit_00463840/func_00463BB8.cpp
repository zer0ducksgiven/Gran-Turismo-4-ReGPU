#include "types.h"
#include "grid_ext.h"

struct S00463BB8 {
    char pad[0x544];
    u8 unk544;
};

struct Obj {
    char pad0[0xE4];
    s32 unkE4;
    S00463BB8 *unkE8;
};

extern "C" s32 func_00463BB8(Obj *arg0) {
    S00463BB8 *p = arg0->unkE8;
    s32 base = arg0->unkE4;
    s32 idx = p->unk544;
    /* GT4 port: grid > 6 cars: m10024[] (the conductor's tail record pointers) past six is overflow storage */
    return *(s32 *)gt4_grid_slot((void *)base, 0x10024, 4, idx);
}
