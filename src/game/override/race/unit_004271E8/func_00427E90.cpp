#include "types.h"

struct Val { s32 a; char *b; s32 flag; f32 c; };

extern "C" f32 func_0042D430(void *a0, f32 t);
extern "C" f32 func_0042A4A8(void *a0, f32 t);
extern "C" void func_0042C300__gt4ford(void *, s32, float, void *) __asm__("_func_0042C300"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline void func_0042C300(void * gt4_f0, s32 gt4_f1, void * gt4_f2, f32 gt4_f3) { func_0042C300__gt4ford(gt4_f0, gt4_f1, gt4_f3, gt4_f2); }
extern "C" void func_0042C348(void *a0, s32 a1, void *a2, f32 f12, f32 f13);
extern "C" void func_0049AC00(f32 f12, f32 f13, f32 f14, f32 f15);
extern "C" void func_0042D820(void *a0, s32 a1);
extern char D_00687678[];

extern "C" void func_00427E90(char *arg0, s32 arg1, s32 arg2, s32 arg3, f32 *out, f32 u12, f32 f13, f32 f14, f32 f15, f32 f16) {
    struct { struct Val v; char pad[96]; } sp__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    struct Val &sp = sp__gt4buf.v;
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
            r = func_0042D430(*(char **)(s0 + 4) + (s1 << 5), u12); /* MIPS: f12 (u12) passed through; a1/a2 unread by callee */
        } else {
            r = func_0042A4A8(*(char **)(s0 + 8) + (s1 << 5), u12); /* MIPS: f12 (u12) passed through; a1/a2 unread by callee */
        }
        if (out != 0) {
            *out = r;
        }
        sp.a = 0;
        sp.b = D_00687678;
        sp.flag = 0;
        if (s2 != 0) {
            func_0042C300(s0, s1, &sp, r);
        } else {
            func_0042C348(s0, s1, &sp, r, f16);
        }
        if (sp.flag != 0) {
            func_0049AC00(sp.c, f13, f14, f15);
        }
        func_0042D820(&sp, 2);
    }
}
