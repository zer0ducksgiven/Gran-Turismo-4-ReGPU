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

extern "C" void func_0030BA08(void *, void *);
extern "C" void func_00255110(void *, void *);
extern "C" void func_00309378(void *, s32);
extern "C" void func_002632D0(s32, void *);
extern "C" void func_002550A0(void *, void *);
extern "C" void func_002550B8(void *, s32);

extern "C" void * func_00263368(s32 *arg0, void *arg1) {
    s32 buf0[4 * 2]; /* one buffer: the decomp split it into 2 pieces */
    s32 buf2[4];
    s32 *p_s0;
    p_s0 = buf2;
    func_0030BA08(p_s0, arg1); /* GT4 port: a1 passes through */
    func_00255110(buf0, p_s0);
    func_00309378(p_s0, 0x2);
    func_002632D0(buf0[0], arg1);
    func_002550A0(arg0, buf0);
    func_002550B8(buf0, 0x2);
    return arg0;
}
