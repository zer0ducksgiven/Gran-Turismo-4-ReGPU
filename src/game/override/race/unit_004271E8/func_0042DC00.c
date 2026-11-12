#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

float func_004860E8__gt4ford(s32, s32, float) __asm__("_func_004860E8"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline float func_004860E8(f32 gt4_f0, s32 gt4_f1, s32 gt4_f2) { return func_004860E8__gt4ford(gt4_f1, gt4_f2, gt4_f0); }               /* extern */
float func_004861A8(s32, f32);                    /* extern */
s32 func_00486388(s32, s32, s32, float);                   /* extern */

struct func_0042DC00_arg0 {
    s32 unk0;
    s32 unk4;
};

float func_0042DC00(void *arg0, f32 fparg0) {
    s32 temp_s1;
    s32 temp_v0;

    temp_s1 = arg0 + 8;
    temp_v0 = func_00486388(temp_s1, ((struct func_0042DC00_arg0 *)arg0)->unk0, ((struct func_0042DC00_arg0 *)arg0)->unk4, fparg0);
    ((struct func_0042DC00_arg0 *)arg0)->unk4 = temp_v0;
    if (temp_v0 != 0) {
        return func_004861A8(temp_v0, fparg0);
    }
    ((struct func_0042DC00_arg0 *)arg0)->unk4 = temp_s1;
    return func_004860E8(fparg0, temp_s1, ((struct func_0042DC00_arg0 *)arg0)->unk0);
}
