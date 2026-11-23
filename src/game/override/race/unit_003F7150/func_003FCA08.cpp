/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: the generated file read the lanes with a dsra32 asm idiom, so it was skipped and
 * recompiled from the EE code instead, and the recompiled call took func_003952C0's 128-bit
 * result as an int in v0 while the C definition returns it through a hidden pointer: the
 * arguments slid one slot, self came in as 0, and loading a course with a runway (Swiss Alps)
 * crashed. Lanes: x = word 0, y = word 1 (dsra32), z = word 2 (the upper half's word 0). */
typedef int I128 __attribute__((mode(TI)));
struct Obj;
struct S;
struct Vec3 { float x, y, z; };
extern "C" I128 func_003952C0(Obj *self, int idx);
extern "C" float func_00395228(S *arg0, int arg1);
extern "C" float func_0036EAD8(float a);
extern "C" void func_003FCA08(Vec3 *out, float *angle, Obj *obj, int idx) {
    I128 q = func_003952C0(obj, idx);
    float lane[4];
    __builtin_memcpy(lane, &q, 16);
    out->x = lane[0];
    out->z = lane[2];
    out->y = lane[1];
    float deg = func_00395228((S *)obj, idx) * 57.29578f;
    *angle = deg;
    *angle = func_0036EAD8(360.0f - deg);
}
