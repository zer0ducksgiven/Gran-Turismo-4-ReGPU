#include "types.h"

/* GT4 port: tools/gen_cargeo_wrappers.py. The EE wrapper passes its arguments and the callee's
 * result through in registers; natively they are carried explicitly, as GT HD declares
 * CarGeometry::GetStepPosition_Z. */
struct VEntry { s16 delta; s16 index; f32 (*fn)(void *, s32, f32); };
struct ObjInner { VEntry *vtbl; };
struct Obj { char pad[0x1C]; ObjInner *inner; };

extern "C" f32 CarGeometry__GetStepPosition_Z(Obj *arg0, s32 a1, f32 a2) {
    ObjInner *in = arg0->inner;
    VEntry *e = &in->vtbl[10];
    return e->fn((char *)in + e->delta, a1, a2);
}
