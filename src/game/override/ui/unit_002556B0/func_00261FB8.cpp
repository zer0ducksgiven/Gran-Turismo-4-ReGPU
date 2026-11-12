/* Override: the original passes the destination (a1) through to the reader constructor. */
#include "types.h"

extern "C" void MRectangleReader__structor_0(void *arg0, s32 dst);
extern "C" void func_0024DB78(void *arg0, s32 arg1);
extern "C" void MRectangleReader__structor_1(void *arg0, s32 arg1);

extern "C" void func_00261FB8(s32 arg0, s32 arg1) {
    char buf[8];
    MRectangleReader__structor_0(buf, arg1);
    func_0024DB78(buf, arg0);
    MRectangleReader__structor_1(buf, 2);
}
