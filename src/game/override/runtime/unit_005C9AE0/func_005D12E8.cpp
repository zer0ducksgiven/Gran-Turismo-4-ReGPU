#include "types.h"

/* port: a progress sink that forwards to the sink it wraps (vtable slot 0x10). The MIPS leaves
   the progress value in f12 for the inner call, so it has to be a parameter here. */

struct VEntry {
    s16 delta;
    s16 index;
    void (*fn)(void *, f32);
};

struct Sub {
    VEntry *vtbl;
};

struct Obj {
    char pad0[0x4];
    Sub *unk58;
};

extern "C" void func_005D12E8(struct Obj *arg0, f32 t) {
    Sub *a1 = arg0->unk58;

    if (a1 != 0) {
        VEntry *e = &a1->vtbl[2];
        e->fn((char *)a1 + e->delta, t);
    }
}
