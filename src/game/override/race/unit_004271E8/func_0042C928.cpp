/* GT4 port: a motion-target vtable method, called as fn(this, x, y, z, w) (func_0042B440 op 19): rotation
 * by quaternion. Without `this` the quaternion read (this, x, y, z). */
#include "types.h"

struct V4 { f32 x, y, z, w; };
struct M4 { f32 m[16]; };
extern "C" void func_0048A970(V4 *, M4 *, f32, f32, f32);
extern "C" void func_004A7698(M4 *);

extern "C" void func_0042C928(void *self, f32 x, f32 y, f32 z, f32 w) {
    struct { M4 v; char pad[96]; } m__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    M4 &m = m__gt4buf.v;
    struct { V4 v; char pad[96]; } v__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    V4 &v = v__gt4buf.v;
    V4 *p = &v;
    p->x = x;
    p->y = y;
    p->z = z;
    p->w = w;
    func_0048A970(&v, &m, 0.0f, 0.0f, 0.0f);
    func_004A7698(&m);
}
