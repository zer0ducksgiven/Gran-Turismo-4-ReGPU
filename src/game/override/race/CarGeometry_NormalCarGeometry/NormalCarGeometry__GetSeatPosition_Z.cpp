#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatZ(Obj *arg0, s32 arg1, f32 a2);

// MIPS: f12 is left untouched and tail-jumps to getSeatZ, so the caller's float is passed through
extern "C" float NormalCarGeometry__GetSeatPosition_Z(Obj *arg0, f32 a1) {
    return NormalCarGeometry__getSeatZ(arg0, arg0->unk4 < 1, a1);
}
