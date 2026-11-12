/* Override: the decomp drops the key (a1) the original passes through to erase, and the return. */
#include "types.h"

s32 func_00305FB0(s32, s32);
s32 func_005EEE58(void *tree, s32 key);

s32 func_00306130(s32 arg0, s32 arg1) {
    char *tree = (char *)arg0 + 0x18;
    if (*(s32 *)(tree + 8) == 0)
        return 0;
    func_005EEE58(tree, arg1);
    return func_00305FB0(arg0, arg1);
}
