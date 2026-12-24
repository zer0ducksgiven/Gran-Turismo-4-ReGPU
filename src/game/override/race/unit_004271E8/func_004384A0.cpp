#include "types.h"

struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *self, s32 a, s32 b);
};

struct Obj {
    s32 handle;
    s32 pad4[2];
    VEntry *vtbl;
};

extern "C" s32 func_00438340(s32 handle, s32 key);

extern "C" void gt4_layout_touched(void); /* GT4 port */
extern "C" s32 func_004384A0(Obj *self, s32 key, s32 value) {
    gt4_layout_touched(); /* GT4 port: an axis given another function: into gt4.ini too (pad_layout.c) */
    s32 r = func_00438340(self->handle, key);
    VEntry *e = &self->vtbl[6];
    return e->fn((char *)self + e->delta, r, value);
}
