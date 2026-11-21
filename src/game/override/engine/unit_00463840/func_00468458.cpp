#include "types.h"

struct Inner {
    char pad0[0xFE0];
    f32 unkFE0;
};

struct Obj {
    char pad0[0x10];
    Inner *unk10;
};

/* GT4 port: on the EE this tail-jumps to func_00468418, which leaves both an int in $v0 and
 * the float func_004683B8(x) * 8 in $f0 (00468438 mul.s $f0). This function is declared float,
 * so its callers read $f0: compute that value here. Calling func_00468418 as a float function
 * popped an empty x87 register (NaN). tools/check_int_returns.py */
extern "C" f32 func_004683B8(f32 x);

extern "C" f32 func_00468458(Obj *arg0) {
    return func_004683B8(arg0->unk10->unkFE0) * 8.0f;
}
