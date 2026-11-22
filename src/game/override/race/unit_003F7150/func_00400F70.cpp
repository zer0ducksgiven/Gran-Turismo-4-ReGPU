#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
extern "C" f32 func_00421BF8(void *arg0, f32 fparg0);
extern "C" f32 func_00400F70(void *arg0, f32 fparg0) {
    f32 v = func_00421BF8(arg0, fparg0);
    v = v > 0.0f ? v : 0.0f;
    return v < 1.0f ? v : 1.0f;
}
