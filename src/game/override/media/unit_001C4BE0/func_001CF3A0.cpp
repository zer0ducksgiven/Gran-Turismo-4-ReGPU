/* The number shown after that name (func_001CF368); -1: none */
#include "types.h"
#include "rygar.h"

struct Obj {
    char pad0[0x48];
    u16 unk48;
    char pad48[0x141 - 0x4A];
    s8 unk141;
};

extern "C" int func_001CF3A0(struct Obj *arg0) { s8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    u16 flag = arg0->unk48 & 1;
    if ((flag & 0xFFFF) == 0) {
        return -1;
    }
    if (gt4_rygar_ce_name(arg0->unk141)) return -1; /* GT4 port: it is in the name */
    return arg0->unk141;

#undef return
}
