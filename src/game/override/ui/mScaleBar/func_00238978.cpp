#include "types.h"

extern char D_00698BB0[];

extern "C" void func_0020D1B8(void *arg0, s32 arg1);
extern "C" void func_0020D738(void *arg0, void *arg1, s32 arg2, s32 arg3, void *arg4, int, int, int);
extern "C" void func_002319A0(s32 arg0, void *arg1);
extern "C" void func_0023DDF0(void *arg0, s32 arg1);
extern "C" void func_0023F8C8(s32 arg0, char *arg1);
extern "C" void func_0023FB80(void *arg0);

extern "C" void func_00238978(char *arg0, s32 arg1, int gt4_a2, int gt4_a3, int gt4_a4, int gt4_a5, int gt4_a6, int gt4_a7) {
    struct { s32 v; char pad[60]; } buf__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    s32 &buf = buf__gt4buf.v;
    if (*(s32 *)(arg0 + 0x104) == 0) {
        func_0023FB80(&buf);
        func_0023F8C8(buf, D_00698BB0);
        func_0023DDF0(&buf, 2);
    }
    char *v = arg0 + 0xF8;
    if (*(s32 *)v != 0) {
        func_0020D738(&buf, v, 2, arg1, arg0, gt4_a5, gt4_a6, gt4_a7);
        func_002319A0(arg1, &buf);
        func_0020D1B8(&buf, 2);
    }
}
