#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
extern "C" void func_0036F710(void *k, f32 x0, f32 y0, f32 x1, f32 y1);
extern "C" void func_0036F948(char *arg0, f32 x0, f32 y0, f32 x1, f32 y1) {
    func_0036F710(arg0 + 8, x0, y0, x1, y1);
}
