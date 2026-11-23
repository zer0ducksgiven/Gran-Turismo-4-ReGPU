#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s64 func_00447BB8(s32);                             /* extern: 64-bit row id (MIPS) */
s32 func_00447E18();                                /* extern */
void func_00448128(long long, s32);                    /* extern: a0 is the 64-bit row id (MIPS) */

s32 func_00448200(s32 arg0, s32 arg1) {
    s32 temp_v0;

    temp_v0 = func_00447E18(arg0, arg1);
    if (temp_v0 != 0) {
        func_00448128(func_00447BB8(temp_v0), arg1);
    }
}
