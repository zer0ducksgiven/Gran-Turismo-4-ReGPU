#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 func_004478B8(long long, s32);                    /* extern */
long long func_00447C00();                                /* extern */

s32 func_00447888(s32 arg0, s32 arg1) {
    return func_004478B8(func_00447C00(arg0, arg1), arg1);
}
