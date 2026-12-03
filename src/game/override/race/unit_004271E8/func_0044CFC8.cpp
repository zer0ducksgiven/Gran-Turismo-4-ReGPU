#include "types.h"

struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *self, s32 a1);
};

struct Obj {
    char *vtbl;
};

extern "C" s32 func_0044D020(void *arg0);
extern char D_0062382C[];

extern "C" s32 func_0044CFC8(Obj *self) {
    s32 s0 = func_0044D020(self);
    /* port: the EE reaches the call below with a1 as func_0044D020's strlen (func_0057F260) left
       it, the 16-byte block holding the name's NUL, and the slot (func_001CF7F0) hands it on to
       func_001CF8D0's picture getter: passed explicitly, the same address */
    const char *name = *(const char **)D_0062382C;
    unsigned n = 0;
    while (name[n]) n++;
    s32 a1 = (s32)(((unsigned)(name + n)) & ~15u);
    VEntry *e = (VEntry *)(self->vtbl + 0x18);
    s32 v = e->fn((char *)self + e->delta, a1);
    return (s0 + v + 0x3F) & ~0x3F;
}
