#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s64 func_00447BB8(s32);                             /* MIPS: returns the full 64-bit row id in v0 */
s32 func_00447E18();                                /* extern */
void func_00448170(s64, s32);                   /* MIPS: a0 = 64-bit row id (result of func_00447BB8) */

s32 func_00448240(s32 arg0, s32 arg1) {
    s32 temp_v0;

    temp_v0 = func_00447E18(arg0, arg1);
    if (temp_v0 != 0) {
        func_00448170(func_00447BB8(temp_v0), arg1);
    }
}
