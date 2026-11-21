#include "types.h"

/* GT4 port: takes the float in $f12 (00468458 lwc1 $f12 before `j 468418`) and passes it on
 * to func_004683B8. Returns the clamped int in $v0; the float product stays in $f0, which
 * func_00468458's callers read (see there). */
f32 func_004683B8(f32 x);
s32 func_00468418(f32 x) {
    s32 v = func_004683B8(x) * 8.0f;
    if (v >= 8) v = 7;
    return v;
}
