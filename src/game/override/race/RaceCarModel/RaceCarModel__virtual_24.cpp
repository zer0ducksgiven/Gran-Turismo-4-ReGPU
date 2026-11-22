#include "types.h"

struct Obj {
    s32 unk0;
    char pad4[0x14];
    char car_model[0x5C8];
};

extern "C" void func_00451D18(void *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 t);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee, which reads it; the decomp
   dropped it, so natively the callee read a stack slot as the time */
extern "C" void RaceCarModel__virtual_24(Obj *arg0, s32 arg1, s32 arg2, s32 arg3, f32 t) {
    func_00451D18(arg0->car_model, arg0->unk0, arg1, arg2, arg3, t);
}
