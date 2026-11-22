/* compiler: ee-gcc2.96-nsa-nosib */
#include "types.h"
#define NULL 0
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
void *memcpy(void *, const void *, unsigned int);

s32 func_003B19F0(s32, s32, s32, s32, s32, s32, f32); /* extern */

s32 StandardComputeDriverPostureCaller__virtual_00(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6, f32 f) {
    return func_003B19F0(arg1, arg2, arg3, arg4, arg5, arg6, f);
}
