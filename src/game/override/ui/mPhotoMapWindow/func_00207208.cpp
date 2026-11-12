#include "types.h"

struct VEntry {
    s16 delta;
    s16 pad;
    void (*fn)(void *, s32); /* GT4 port: a1 (the root) passes through untouched on the EE */
};

struct Obj {
    s32 m0;
    VEntry *vtbl;
};

extern "C" u64 func_00266088(Obj *arg0);
extern "C" void func_00266100(Obj *arg0, s32 arg1);
extern "C" u64 func_00266128(Obj *arg0);
extern "C" void func_002661A0(Obj *arg0, s32 arg1);

extern "C" void func_00207208(Obj *arg0, s32 arg1, Obj *arg2) {
    VEntry *entry;

    entry = arg2->vtbl + 92;
    entry->fn((char *)arg2 + entry->delta, arg1);
    if (func_00266088(arg2) != 0) {
        func_00266100(arg0, 1);
    }
    if (func_00266128(arg2) != 0) {
        func_002661A0(arg0, 1);
    }
}
