/* compiler: ee-gcc2.96-nosib */
#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 func_00485B28(s32, u64, void (*arg2)(s64));       /* extern; the 64-bit name hash, whole */
unsigned long long func_00485BA0(s32 name);            /* extern */

extern char D_00463560[];
extern char D_00624898[];
s32 func_004857C8(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6) {
    return func_00485B28((s32)D_00624898, func_00485BA0(arg0), (s32)D_00463560);
}
