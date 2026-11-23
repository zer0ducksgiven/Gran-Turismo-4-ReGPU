#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatX(Obj *arg0, s32 arg1, float t); // MIPS: tail call, f12 passes through

extern "C" float NormalCarGeometry__GetSeatPosition_X(Obj *arg0, float t) { // MIPS: t arrives in f12
    return NormalCarGeometry__getSeatX(arg0, arg0->unk4 < 1, t);
}
