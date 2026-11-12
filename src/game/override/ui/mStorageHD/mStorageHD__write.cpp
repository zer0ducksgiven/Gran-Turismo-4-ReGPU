#include "types.h"

struct Rep {
    s32 len;
    s32 cap;
    s32 ref;
    s32 sel;
};

struct Str {
    char *p;
    char pad[0xC];
};

struct S00659988 {
    const char *name;
};

extern char D_00699020[];
extern char D_00699028[];
extern "C" void func_0057DA20(void *, void *, void *, void *);
extern "C" s32 func_005B2DF0(void *, s32, s32);
extern "C" s32 func_005B36A8(s32, s32, void *);
extern "C" void func_005B3080(s32);

extern "C" s32 mStorageHD__write(s32 *arg0, void *arg1, s32 arg2, char **arg3) {
    s32 buf0[4 * 8]; /* one buffer: the decomp split it into 8 pieces */
    s32 v_s2;
    s32 v_s0;
    func_0057DA20(buf0, &D_00699020, &D_00699028, arg1);
    v_s2 = func_005B2DF0(buf0, 0x202, 0x1a4);
    if (v_s2 >= 0) {
        v_s0 = func_005B36A8(v_s2, arg2, arg3);
        func_005B3080(v_s2);
        return v_s0;
    }
    return -0x1;
}
