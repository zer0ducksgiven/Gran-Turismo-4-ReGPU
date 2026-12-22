#include "types.h"

/* CompareRev: the reversed order of a garage sort, compare(b, a).
   GT4 port: the decomp passed only b. On the PS2 (and the 64-bit build) a was still in the second argument's register;
   the 32-bit build takes arguments off the stack, so the comparison got whatever was there and the sort crashed. */
typedef s32 (*FnPtr)(s32, s32);

struct Obj005C9B30 {
    char pad0[0x4];
    FnPtr unk4;
};

extern "C" s32 func_005C9B30(struct Obj005C9B30 *arg0, s32 arg1, s32 arg2) {
    return arg0->unk4(arg2, arg1);
}
