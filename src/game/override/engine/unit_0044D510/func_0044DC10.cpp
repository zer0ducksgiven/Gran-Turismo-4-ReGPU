#include "types.h"

struct Obj {
    char pad[0x24];
    f32 unk24;
    f32 unk28;
};

extern struct Obj *PDISTD__global_font_manager;

/* port: called as (font, x, y) (func_0044DBC0); the MIPS ignores a0 and reads f12 / f13, which the
   decomp's (f32, f32) took from the pointer's slot */
extern "C" void func_0044DC10(void *unused, f32 fparg0, f32 fparg1) {
    struct Obj *temp_v1 = PDISTD__global_font_manager;
    temp_v1->unk24 = fparg0;
    temp_v1->unk28 = fparg1;
}

extern "C" void func_0044DC28(void) {
}
