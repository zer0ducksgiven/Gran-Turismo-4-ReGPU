#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" s32 func_004596F8(s32 arg0, s32 arg1, f32 fparg0);

extern "C" s32 func_003ED928(s32 *arg0, s32 *arg1, f32 fparg0) {
    return func_004596F8(*arg0, *arg1, fparg0);
}
