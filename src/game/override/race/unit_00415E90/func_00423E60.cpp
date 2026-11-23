typedef int u128 __attribute__((mode(TI)));

union Quat {
    float v[4];
    u128 q;
};

extern "C" void func_00487830(Quat *q, const float *v, float angle); /* MIPS: a1 is untouched = our own a1 (read as a vector by the callee), f12 = angle */
extern "C" Quat Numerical_Math__Quaternion__rotate(const Quat *q, const void *axis);

static inline void fromAngle(Quat *q, const float *v, const float &a) { func_00487830(q, v, a); }

extern "C" void func_00423E60(Quat *out, const float *unused, const void *axis, const float *angle, Quat *rot) {
    struct { Quat v; char pad[96]; } q__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Quat &q = q__gt4buf.v;
    float a = *angle;
    fromAngle(&q, unused, a);
    const Quat &r = Numerical_Math__Quaternion__rotate(&q, axis);
    out->q = r.q;
    if (rot)
        rot->q = q.q;
}
