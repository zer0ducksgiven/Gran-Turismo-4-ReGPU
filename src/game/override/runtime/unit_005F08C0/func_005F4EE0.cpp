#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

extern "C" void *func_0046BF78(char *arg0, s32 arg1, f32 t);

extern "C" void *func_005F4EE0(char *arg0, f32 t) {
    return func_0046BF78(arg0 + 0xDA50, 0, t);
}
