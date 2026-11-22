/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
struct Mat44 {
    float m[4][4];
};

struct Rot {
    float v[4];
    Rot(float angle) __asm__("_func_0048AF20");
    void toMatrix(Mat44 *out, float x, float y, float z) __asm__("_func_0048A8B0");
};

struct Elem {
    char data[0x40];
    void set(Mat44 *m) __asm__("_func_00489BA0");
};

struct Obj {
    int m0;
    int m4;
    int cur;
    Elem elems[1];
};

extern "C" void func_0042CBA8(Obj *o, float angle) {
    Rot r(angle);
    struct { Mat44 v; char pad[112]; } m__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Mat44 &m = m__gt4buf.v;
    r.toMatrix(&m, 0.0f, 0.0f, 0.0f);
    o->elems[o->cur].set(&m);
}
