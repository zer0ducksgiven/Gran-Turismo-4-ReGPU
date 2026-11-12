#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);
#include "m2c_macros.h"

void * func_00359538(void *);
float func_00344E48(void *, u8, f32);             /* extern */

float func_0035A370(void *arg0, s32 arg1, f32 fparg0) {
    return func_00344E48(arg0, M2C_FIELD((func_00359538(arg0) + arg1), u8 *, 0xC), fparg0);
}
