#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatX(Obj *arg0, s32 arg1, float fparg0);

/* MIPS: f12 (the virtual's float argument) is passed through untouched to getSeatX */
extern "C" float NormalCarGeometry__GetOppositeSeatPosition_X(Obj *arg0, float fparg0) {
    return NormalCarGeometry__getSeatX(arg0, arg0->unk4 != 0, fparg0);
}
