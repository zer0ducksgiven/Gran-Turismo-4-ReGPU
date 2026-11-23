#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatY(Obj *arg0, s32 arg1, float fparg0);

/* MIPS: f12 (the virtual's float argument) is passed through untouched to getSeatY */
extern "C" float NormalCarGeometry__GetSeatPosition_Y(Obj *arg0, float fparg0) {
    return NormalCarGeometry__getSeatY(arg0, arg0->unk4 < 1, fparg0);
}
