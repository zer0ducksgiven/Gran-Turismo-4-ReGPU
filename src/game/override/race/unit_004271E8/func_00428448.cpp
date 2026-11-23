#include "types.h"

struct Buf { char pad[0x30]; };

extern "C" f32 func_0042D430(void *a0, f32 t); // MIPS: a0 = element, f12 = our own f12 (u12) untouched; a1/a2 are not arguments
extern "C" f32 func_0042A4A8(void *a0, f32 t); // MIPS: same - a0 + f12 (u12) pass-through
extern "C" void func_0042CEA8(void *a0, s32 a1);
extern "C" void func_0042C300__gt4ford(void *, s32, float, void *) __asm__("_func_0042C300"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline void func_0042C300(void * gt4_f0, s32 gt4_f1, void * gt4_f2, f32 gt4_f3) { func_0042C300__gt4ford(gt4_f0, gt4_f1, gt4_f3, gt4_f2); }
extern "C" void func_0042C348(void *a0, s32 a1, void *a2, f32 f12, f32 f13);
extern "C" void func_0042CF10(void *a0, s32 a1);

extern "C" void func_00428448(char *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 *out, f32 u12, f32 f13) {
    struct { struct Buf v; char pad[112]; } sp__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    struct Buf &sp = sp__gt4buf.v;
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
            r = func_0042D430(*(char **)(s0 + 4) + (s1 << 5), u12);
        } else {
            r = func_0042A4A8(*(char **)(s0 + 8) + (s1 << 5), u12);
        }
        if (out != 0) {
            *out = r;
        }
        func_0042CEA8(&sp, arg4);
        if (s2 != 0) {
            func_0042C300(s0, s1, &sp, r);
        } else {
            func_0042C348(s0, s1, &sp, r, f13);
        }
        func_0042CF10(&sp, 2);
    }
}
