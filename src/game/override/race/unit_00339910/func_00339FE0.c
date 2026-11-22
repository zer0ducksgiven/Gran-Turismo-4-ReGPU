#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
void func_0033AEA0(void *dst, void *o, f32 time);
void func_0033ADE8(void *a, s32 b);
void func_00339FE0(s32 arg0, void *o, f32 time) {
    char sp[0x50];
    func_0033AEA0(sp, o, time);
    func_0033ADE8(sp, arg0);
}
