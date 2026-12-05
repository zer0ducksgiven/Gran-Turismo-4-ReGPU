/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u128 __attribute__((mode(TI)));
union Vec { struct { float x,y,z,w; }; u128 q; Vec() {} Vec(const Vec &v) { q = v.q; } };
struct Obj { Vec v; float m[16]; };
extern "C" void func_00489300(Vec *, const float *, const Vec *);
/* GT4 port: func_00489300 writes x, y and z only, and the MIPS returns its stack word as w. On the PS2 that
 * word is what func_00421C58 left there: the driver's callers (func_00416FD8, func_0041D140, func_0041AA50)
 * build the transform with it just before, at the same depth, and its packed 3x3 puts element 7 where w
 * lands. Natively w was any stack word, and the hand solver reads it. */
extern "C" Vec func_004187A0(Obj *self, const Vec *v, int gt4_p2 = 0) {
    struct { Vec v; char pad[48]; } t__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Vec &t = t__gt4buf.v;
    t.w = self->m[7];
    func_00489300(&t, self->m, v);
    t.x += self->v.x;
    t.y += self->v.y;
    t.z += self->v.z;
    return t;
}
