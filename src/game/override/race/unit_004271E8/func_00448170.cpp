/* GT4 port: Vspec tidies the names cars have (src/hal/vspec.cpp) */
#include "vspec.h"
#include "types.h"

struct Loc {
    s32 unk0;
    s32 unk4;
};

extern s32 D_0062378C;

extern "C" s32 SPEC_DATABASE__GetCarNameInfo(long long, Loc *); /* MIPS: a0 is the untouched 64-bit row id */
extern "C" char *func_00449CD8(s32, s32);
extern "C" char *func_005A609C(char *, const char *);

extern "C" void func_00448170(long long self, char *out) { /* MIPS: a0 is a 64-bit row id passed straight through */
    struct { Loc v; char pad[32]; } loc__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Loc &loc = loc__gt4buf.v;
    if (SPEC_DATABASE__GetCarNameInfo(self, &loc))
        func_005A609C(out, gt4_vspec_car_name((const char *)func_00449CD8(D_0062378C, loc.unk4)));
}
