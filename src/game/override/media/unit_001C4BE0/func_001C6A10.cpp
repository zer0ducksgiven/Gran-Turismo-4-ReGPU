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

extern char D_00693D90[];
extern "C" void func_0057DA20(void *, void *, void *);
extern "C" void func_004AE230(void *, void *, s32);
extern "C" void memcpy(s32, s32, s32);
extern "C" void func_00575DA0(s32);

struct func_001C6A10_arg0 {
    char pad0[0xBD0];
    s32 unkBD0;
};

extern "C" s32 func_001C6A10(s32 *arg0, void *arg1, s32 arg2) {
    s32 buf0[4 * 4]; /* one buffer: the decomp split it into 4 pieces */
    s32 buf4[8]; /* the loaded file: one block of 32 bytes, its data at +0x10 */
    s32 v_s1;
    s32 v_s0;
    func_0057DA20(buf0, &D_00693D90, arg1);
    func_004AE230(buf4, buf0, 0x1);
    v_s1 = buf4[2];
    v_s0 = (v_s1 < arg2);
    if (v_s0) {
        memcpy(((struct func_001C6A10_arg0 *)arg0)->unkBD0, buf4[4], v_s1);
    } else {
        v_s1 = -0x1;
    }
    func_00575DA0(buf4[4]);
    return v_s1;
}
