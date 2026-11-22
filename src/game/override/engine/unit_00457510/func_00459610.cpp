#include "types.h"

struct Vec3 {
    f32 x, y, z;
};

/* the state object's getters take (out, this, index, time) natively (func_0045A9B0) */
struct VEntry {
    short delta;
    short index;
    void (*fn)(Vec3 *, void *, s32, f32);
};

struct Obj {
    VEntry *vtbl;
};

extern "C" void func_004A79B0(f32 a);
extern "C" void func_004A7988(f32 a);
extern "C" void func_004A79D8(f32 a);

/* port: the MIPS calls the rotation getter with f12 (the time) untouched; the decomp dropped it */
extern "C" void func_00459610(Obj *o, f32 t) {
    struct { Vec3 v; char pad[32]; } r__gt4buf; /* the callee may fill more of the caller's stack */
    Vec3 &r = r__gt4buf.v;
    VEntry *e = &o->vtbl[4];
    e->fn(&r, (char *)o + e->delta, 0, t);
    func_004A79B0(r.y);
    func_004A7988(r.x);
    func_004A79D8(r.z);
}
