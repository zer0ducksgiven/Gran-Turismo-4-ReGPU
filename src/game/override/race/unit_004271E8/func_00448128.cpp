/* GT4 port: Vspec tidies the names cars have (src/hal/vspec.cpp) */
#include "vspec.h"
#include "types.h"

extern s32 D_0062378C;
extern "C" s32 SPEC_DATABASE__GetCarNameInfo(long long, s32 *); /* MIPS: a0 is the 64-bit row id */
extern "C" s32 func_00449CD8(s32, s32);
extern "C" void func_005A609C(void *, s32);

/* MIPS: a0 (64-bit id) is passed through untouched */
extern "C" void func_00448128(long long self, void *out) {
    s32 t[4];
    if (SPEC_DATABASE__GetCarNameInfo(self, t)) {
        func_005A609C(out, (s32)gt4_vspec_car_name((const char *)func_00449CD8(D_0062378C, t[0])));
    }
}
