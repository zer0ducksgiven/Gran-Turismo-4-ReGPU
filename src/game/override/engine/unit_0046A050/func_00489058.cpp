typedef int s32;

extern "C" void func_00488E28(void *arg0, void *, void *, float); // MIPS: a0 out, a1/a2 the two rotations, f12 t
extern "C" void func_0048D510(void *arg0, void *arg1);

/* port: a1, a2 and f12 go through untouched to func_00488E28 (the decomp dropped the float) */
extern "C" void func_00489058(void *arg0, void *gt4_p1, void *gt4_p2, float t) {
    char buf[0x10];
    func_00488E28(buf, gt4_p1, gt4_p2, t);
    func_0048D510(arg0, buf);
}
