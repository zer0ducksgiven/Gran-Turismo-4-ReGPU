#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float MTRGeometry__getSeatY(Obj *arg0, s32 arg1);

extern "C" float MTRGeometry__GetOppositeSeatPosition_Y(Obj *arg0) {
    return MTRGeometry__getSeatY(arg0, arg0->unk4 != 0);
}
