#include "types.h"

struct Obj {
    char pad[0x4];
    u32 unk4;
};

extern "C" float NormalCarGeometry__getSeatZ(Obj *arg0, s32 arg1, f32 fparg0); // MIPS: tail call, f12 passes through

extern "C" float NormalCarGeometry__GetOppositeSeatPosition_Z(Obj *arg0, f32 fparg0) { // MIPS: f12 (float param) untouched, forwarded to getSeatZ
    return NormalCarGeometry__getSeatZ(arg0, arg0->unk4 != 0, fparg0);
}
