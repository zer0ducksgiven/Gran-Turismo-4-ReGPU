#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
f32 func_00359568(void *t, f32 v);
struct func_00366300_arg0 {
    char pad0[0x10];
    f32 unk10;
};
f32 func_00366300(void *arg0, f32 v) {
    return func_00359568((char *)arg0 + 0x24, v) * ((struct func_00366300_arg0 *)arg0)->unk10;
}
