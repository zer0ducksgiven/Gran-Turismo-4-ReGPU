#include "types.h"

/* GT4 port: returns the virtual's result. The original tail-calls vtable slot 3 and leaves its v0
 * in place (MMemoryCardManager::isConnect reads it); the upstream draft declared it void. */
struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *);
};

struct ObjInner {
    VEntry *vtbl;
};

struct Obj {
    char pad[0x30];
    ObjInner *unk30;
};

extern "C" s32 func_001D2840(Obj *arg0) {
    ObjInner *a1 = arg0->unk30;
    VEntry *e = &a1->vtbl[3];

    return e->fn((char *)a1 + e->delta);
}
