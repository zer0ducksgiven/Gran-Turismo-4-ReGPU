/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct O {
    char pad[0x30];
    int i30; int i34;
    int a38[6]; int a50[6]; int a68[6];
    float f80[6]; float f98[6];
    int aB0[6]; int aC8[6];
};
struct Ctx3 { char pad[0xF8A0]; int n; };
struct Ctx2 { char pad[0x9684]; int tbl[1]; };
struct Msg { float v[4]; int flag; int val; };
extern "C" void func_003CBA88(O *, int, void *, int) throw();
extern "C" int func_003CBD00(O *, Ctx3 *, int, void *, int, int, int *);
extern "C" int func_00427800__gt4ford(float *, int, float, float) __asm__("_func_00427800"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline int func_00427800(float * gt4_f0, float gt4_f1, int gt4_f2, float gt4_f3) { return func_00427800__gt4ford(gt4_f0, gt4_f2, gt4_f1, gt4_f3); }
extern "C" void func_00429BC0(void *, void *);
extern "C" void func_003CBB28(O *o, void *a1, Ctx2 *a2, Ctx3 *a3, float f)
{
    int i = 0;
    struct { int v; char pad[60]; } sp0__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    int &sp0 = sp0__gt4buf.v;
    struct { Msg v; char pad[144]; } m__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Msg &m = m__gt4buf.v;
    o->i30 = 0;
    o->i34 = 0;
    /* GT4 port: grid > 6 cars: this object keeps 6 cars' worth of state; the rest are left out */
    int n = a3->n < GT4_GRID_GAME || !gt4_grid_on() ? a3->n : GT4_GRID_GAME;
    if (n > 0) {
        do {
            int tb = a2->tbl[i];
            o->a38[i] = 0;
            sp0 = 0;
            int r = func_003CBD00(o, a3, i, a2, o->aB0[i], tb, &sp0);
            o->aB0[i] = r;
            if (r < 0) {
                o->f98[i] = o->f80[i] = 0.0f;
                o->a50[i] = 0;
                o->a68[i] = 0;
            } else {
                o->f98[i] = o->f98[i] + f;
                if (sp0 != 0) {
                    func_003CBA88(o, i, a2, o->aB0[i]);
                } else {
                    float *pv = m.v;
                    func_00427800(pv, o->f80[i], o->aC8[i], f);
                    m.flag = 1;
                    m.val = o->aB0[i];
                    func_00429BC0(a1, &m);
                    o->f80[i] = *pv;
                }
            }
            i++;
        } while (i < n);
    }
}
