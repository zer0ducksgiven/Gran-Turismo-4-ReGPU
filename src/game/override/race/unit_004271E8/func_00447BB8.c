#include "types.h"
void *memcpy(void *, const void *, unsigned int);

long long func_00447C00();                                /* extern */
long long func_00447C28(s32);                             /* extern */

/* MIPS: v1/v0 are the full 64-bit row id (daddu, 64-bit compare with -1); callers pass it on as a 64-bit a0 */
s64 func_00447BB8(s32 arg0) {
    s64 var_v1;

    var_v1 = func_00447C00(arg0);
    if (var_v1 == -1) {
        var_v1 = func_00447C28(arg0);
    }
    return var_v1;
}
