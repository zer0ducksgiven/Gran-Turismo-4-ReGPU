/* GT4 port: Vspec tidies the names cars have (src/hal/vspec.cpp) */
#include "vspec.h"
#include "types.h"

struct Info {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
};

extern s32 D_0062378C;

extern "C" s32 SPEC_DATABASE__GetCarNameInfo(long long, Info *info);
extern "C" const char *func_00449CD8(s32 a, s32 b);
extern "C" char *func_005A609C(char *dst, const char *src);

extern "C" void func_004481B8(s32 id, char *out) {
    Info info;
    if (SPEC_DATABASE__GetCarNameInfo(id, &info)) {
        func_005A609C(out, gt4_vspec_car_name((const char *)func_00449CD8(D_0062378C, info.unk8)));
    }
}
