#include "types.h"

/* GT4 port: the MIPS (003CCB9C jal 5792F0, then no write to $f0 before jr ra) leaves
 * mBlockTransition__getBlock's random value in $f0, and every caller reads it as this function's
 * float result. The decomp wrote it as void, so natively the callers popped an empty x87 register
 * (NaN). Return the value. tools/check_int_returns.py */
extern "C" void func_005792E8(s32 *arg0, s32 arg1);
extern "C" f32 mBlockTransition__getBlock(s32 *arg0, f32 fparg0, f32 fparg1);

struct func_003CCB60_arg0 {
    char pad0[0x96D0];
    s32 unk96D0;
};

extern "C" f32 func_003CCB60(void *arg0, f32 fparg0, f32 fparg1) {
    struct { s32 v; char pad[60]; } sp0__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    s32 &sp0 = sp0__gt4buf.v;
    struct func_003CCB60_arg0 *self = (struct func_003CCB60_arg0 *)arg0;

    func_005792E8(&sp0, self->unk96D0);
    f32 r = mBlockTransition__getBlock(&sp0, fparg0, fparg1);
    self->unk96D0 = sp0;
    return r;
}
