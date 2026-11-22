#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
void *memcpy(void *, const void *, unsigned int);

f32 func_0040F718(f32, f32);                                /* extern */

f32 func_0040F748(f32 fparg0, f32 fparg1) {
    return func_0040F718(fparg0, fparg1) * 0.39999998f;
}
