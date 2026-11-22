#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" f32 func_00393CB8(f32);

extern "C" f32 func_00393CF0(f32 arg0) {
    return 1.5707963f - func_00393CB8(arg0);
}
