#include "types.h"

/* GT4 port: tools/gen_cargeo_wrappers.py. The EE wrapper passes its arguments and the callee's
 * result through in registers; natively they are carried explicitly, as GT HD declares
 * CarGeometry::DoesLieOnBelly. */
struct VEntry { s16 delta; s16 index; s32 (*fn)(void *); };
struct ObjInner { VEntry *vtbl; };
struct Obj { char pad[0x1C]; ObjInner *inner; };

extern "C" s32 CarGeometry__DoesLieOnBelly(Obj *arg0) {
    ObjInner *in = arg0->inner;
    VEntry *e = &in->vtbl[48];
    return e->fn((char *)in + e->delta);
}
