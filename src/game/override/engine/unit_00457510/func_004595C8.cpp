#include "types.h"

struct V3 { f32 x, y, z; f32 pad; };
/* the state object's getters take (out, this, index, time) natively (func_0045A9E0) */
struct VEntry { s16 delta; s16 index; void (*fn)(V3 *, void *, s32, f32); };
struct Obj { VEntry *vtbl; };
extern "C" void func_004A7844(f32, f32, f32);

/* port: the MIPS calls the position getter with f12 (the time) untouched; the decomp dropped it */
extern "C" void func_004595C8(Obj *o, f32 t) {
    struct { V3 v; char pad[32]; } v__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    V3 &v = v__gt4buf.v;
    VEntry *e = &o->vtbl[5];
    e->fn(&v, (char *)o + e->delta, 0, t);
    func_004A7844(v.x, v.y, v.z);
}
