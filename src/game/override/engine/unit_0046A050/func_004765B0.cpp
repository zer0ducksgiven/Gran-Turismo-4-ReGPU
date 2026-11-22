#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *self, void *sender, s32 msg);
};
struct Owner {
    char pad0[0x5C];
    VEntry *vtbl;
};
struct Obj {
    Owner *owner;
    char pad4[0x3C];
    char sub[1];
};
extern "C" void func_0047CFA0(void *sub, f32 x, f32 y);
extern "C" s32 func_004765B0(Obj *self, f32 x, f32 y) {
    func_0047CFA0(self->sub, x, y);
    Owner *o = self->owner;
    if (o) {
        VEntry *e = &o->vtbl[6];
        return e->fn((char *)o + e->delta, self, 8);
    }
    return 0;
}
