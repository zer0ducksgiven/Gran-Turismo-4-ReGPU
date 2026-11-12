#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 func_00457300(s32, s32, s32);           /* extern */
s32 ModelSet2__evalHostMethod(...);                            /* extern */

void func_004573B8(s32 arg0, s32 arg1, int gt4_p2 = 0) {
    if (arg1 != 0) {
        ModelSet2__evalHostMethod(arg0, arg1, gt4_p2);
        func_00457300(arg0, 1, arg1);
    }
}
