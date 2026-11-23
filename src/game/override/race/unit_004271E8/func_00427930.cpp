#include "types.h"

extern "C" f32 func_0042D430(void *a0, f32 t); // MIPS: a0 + f12 (the incoming f12, untouched)
extern "C" f32 func_0042A4A8(void *a0, f32 t); // MIPS: a0 + f12 (the incoming f12, untouched)
extern "C" void func_0042AD90(void *a0);
extern "C" void func_004A53F8(...);
extern "C" void func_004A7454(...);
extern "C" void func_0042C300__gt4ford(void *, s32, float, void *) __asm__("_func_0042C300"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline void func_0042C300(void * gt4_f0, s32 gt4_f1, void * gt4_f2, f32 gt4_f3) { func_0042C300__gt4ford(gt4_f0, gt4_f1, gt4_f3, gt4_f2); }
extern "C" void func_0042C348(void *a0, s32 a1, void *a2, f32 f12, f32 f13);
extern "C" void func_004A5400(...);
extern "C" void func_0042B078(void *a0);
extern "C" void func_0042ADF8(void *a0, s32 a1);

extern "C" void func_00427930(char *arg0, s32 arg1, s32 arg2, s32 arg3, f32 *out, f32 unused, f32 fparg1) {
    struct Val { s32 a, b, c, d; char pad[0x40]; } sp;
    char *v = *(char **)(arg0 + 4);
    if (v != 0) {
        s32 s1;
        s32 s2;
        if (arg2 >= 0) {
            s1 = arg2;
            s2 = 1;
        } else {
            if (arg3 < 0) {
                return;
            }
            s1 = arg3;
            s2 = 0;
        }
        char *s0 = *(char **)(v + 0x10) + (arg1 << 4);
        f32 r;
        if (s2 != 0) {
            r = func_0042D430(*(char **)(s0 + 4) + (s1 << 5), unused);
        } else {
            r = func_0042A4A8(*(char **)(s0 + 8) + (s1 << 5), unused);
        }
        if (out != 0) {
            *out = r;
        }
        func_0042AD90(&sp);
        func_004A53F8(arg0, arg1, arg2, arg3);
        func_004A7454(arg0, arg1, arg2, arg3);
        if (s2 != 0) {
            func_0042C300(s0, s1, &sp, r);
        } else {
            func_0042C348(s0, s1, &sp, r, fparg1);
        }
        func_004A5400(arg0, arg1, arg2, arg3);
        if (sp.d != 0) {
            func_0042B078(&sp);
        }
        func_0042ADF8(&sp, 2);
    }
}
