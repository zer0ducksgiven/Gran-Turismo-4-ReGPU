/* Locks arg0 (the draft dropped the argument, so the lock went to whatever was in the register
 * and its waiter list was written over a live UI page), looks up arg1 in its table and, when
 * found, calls arg2 with the 64-bit value at entry + 8. Returns whether it was found. */
#include "types.h"

s32 func_004859A0(void *, u64);
void func_00576788(void *);
void func_005767C0(void *);

struct func_00485B28_arg0 {
    char pad0[0x30];
    char *unk30;
};

/* Port: the key is the 64-bit name hash (func_00485BA0); as an s32 it never matched the keys
 * func_00463000 stored, so no menu sound effect ever played. */
s32 func_00485B28(struct func_00485B28_arg0 *arg0, u64 arg1, void (*arg2)(s64)) {
    s32 found = 0;
    s32 i;

    func_00576788(arg0);
    i = func_004859A0(arg0, arg1);
    if (i >= 0) {
        found = 1;
        arg2(*(s64 *)(arg0->unk30 + i * 0x10 + 8));
    }
    func_005767C0(arg0);
    return found;
}
