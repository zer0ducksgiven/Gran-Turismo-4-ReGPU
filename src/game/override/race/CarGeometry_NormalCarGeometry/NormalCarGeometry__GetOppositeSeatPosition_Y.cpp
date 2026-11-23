#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatY(Obj *arg0, s32 arg1, f32 a2);

// MIPS: f12 is left untouched and tail-jumps to getSeatY, so the caller's float is passed through
extern "C" float NormalCarGeometry__GetOppositeSeatPosition_Y(Obj *arg0, f32 a1) {
    return NormalCarGeometry__getSeatY(arg0, arg0->unk4 != 0, a1);
}
