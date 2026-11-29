#include "types.h"

struct Vec3 { f32 x, y, z; char pad[4]; };
/* the state object's getters take (out, this, index, time) natively (func_0045AA70, func_003D7150):
   the MIPS reads the time from f12 whatever the int slots hold; x86 needs it in the fourth slot */
struct VEntry { short delta; short index; void (*fn)(Vec3 *, void *, s32, f32); };
struct Obj { VEntry *vtbl; };
extern "C" void func_004A79B0(f32);
extern "C" void func_004A7988(f32);
extern "C" void func_004A79D8(f32);

/* port: the MIPS calls the rotation getter with f12 (the time) untouched; the decomp dropped it */
extern "C" void func_004596A8(Obj *o, f32 t) {
    struct { Vec3 v; char pad[32]; } v__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Vec3 &v = v__gt4buf.v;
    VEntry *e = o->vtbl + 7;
    e->fn(&v, (char *)o + e->delta, 0, t);
    func_004A79B0(v.y);
    func_004A7988(v.x);
    func_004A79D8(v.z);
}
