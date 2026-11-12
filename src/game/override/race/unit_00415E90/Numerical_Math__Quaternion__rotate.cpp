/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u128 __attribute__((mode(TI)));
struct V {
    float x, y, z, w;
    V() {}
    V(const V &o) { *(u128 *)this = *(const u128 *)&o; }
} __attribute__((aligned(16)));
extern "C" void func_00486FF8(int a, V *out, int);
extern "C" V Numerical_Math__Quaternion__rotate(int a, int gt4_p1 = 0, int gt4_p2 = 0) {
    struct { V v; char pad[32]; } r__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    V &r = r__gt4buf.v;
    func_00486FF8(a, &r, gt4_p1); /* GT4 port: a2 is the vector (a0 is the hidden result) */
    return r;
}
