/* port: the new fade goes in before the old one is let go of: see func_002310F0.cpp */
#include "types.h"

struct Obj {
    char pad0[0x6D8];
    s32 h;
};

extern "C" void func_0024C7D8(void *arg0, s32 *arg1);
extern "C" void func_0024C808(void *arg0, int arg1);
extern "C" void func_0022F6A0(Obj *self);
extern "C" void func_003285A8(s32 arg0);
extern "C" void func_003285F8(s32 arg0);

extern "C" void func_0022FB60(Obj *self) {
    s32 buf[4];
    struct { s32 v; char pad[60]; } zero__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    s32 &zero = zero__gt4buf.v;
    s32 *dst;
    s32 newVal;
    s32 oldVal;
    func_0022F6A0(self);
    zero = 0;
    func_0024C7D8(buf, &zero);
    dst = &self->h;
    if (dst != buf) {
        newVal = buf[0];
        if (newVal != 0) {
            func_003285A8(newVal);
        }
        oldVal = *dst;
        *dst = newVal;
        if (oldVal != 0) {
            func_003285F8(oldVal);
        }
    }
    func_0024C808(buf, 2);
}
