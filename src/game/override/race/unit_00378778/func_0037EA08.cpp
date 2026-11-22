/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
static inline float sqrtf_(float x)
{
    float r;
    (r) = __builtin_sqrtf(x);
    return r;
}

struct Vec3 {
    float x, y, z;
    Vec3() {}
    void set(float ax, float ay, float az) { x = ax; y = ay; z = az; }
};

extern "C" int func_0034C518(void *obj, int kind, int index, Vec3 *pos, float t);
extern "C" void func_005F5268(Vec3 *v, Vec3 *sub);
extern "C" float func_005F5010(Vec3 *v);

extern "C" float func_0037EA08(void *obj, Vec3 *target, float t)
{
    struct { Vec3 v; char pad[48]; } d__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Vec3 &d = d__gt4buf.v;
    struct { Vec3 v; char pad[48]; } pos__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Vec3 &pos = pos__gt4buf.v;
    if (func_0034C518(obj, 6, 0, &pos, t) < 0)
        return 30.0f;
    d.set(pos.x, pos.y, pos.z);
    func_005F5268(&d, target);
    return sqrtf_(func_005F5010(&d));
}
