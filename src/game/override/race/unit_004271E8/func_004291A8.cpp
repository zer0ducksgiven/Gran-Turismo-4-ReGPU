struct St { char p[8]; float x, y, z; int pad[2]; int ok; };
struct Ent { int p0; char *t4; char *t8; };
struct Tab { char p[0x10]; char *ents; };
struct A { int f0; Tab *f4; };
extern "C" void func_0042AB30(St *s, int a, int b);
extern "C" float func_0042A4A8(char *p, float t);
extern "C" float func_0042D430(char *p, float t);
extern "C" int func_0042C300__gt4ford(Ent *, int, float, St *) __asm__("_func_0042C300"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline int func_0042C300(Ent * gt4_f0, int gt4_f1, St * gt4_f2, float gt4_f3) { return func_0042C300__gt4ford(gt4_f0, gt4_f1, gt4_f3, gt4_f2); }
extern "C" int func_0042C348(Ent *e, int i, St *s, float t, float u);

extern "C" int func_004291A8(A *self, int arg1, int arg2, int arg3, int arg4, int count, float *o1, float *o2, float *o3, float f0, float f1) {
    struct { St v; char pad[112]; } st__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    St &st = st__gt4buf.v;
    int idx;
    int sel;
    if (self->f4 == 0) return 0;
    if (arg2 >= 0) {
        idx = arg2;
        sel = 1;
    } else if (arg3 >= 0) {
        idx = arg3;
        sel = 0;
    } else {
        return 0;
    }
    Ent *e = (Ent *)(self->f4->ents + arg1 * 0x10);
    float t;
    if (sel) t = func_0042D430(e->t4 + (idx << 5), f0);
    else t = func_0042A4A8(e->t8 + (idx << 5), f0);
    func_0042AB30(&st, arg4, count);
    if (sel) func_0042C300(e, idx, &st, t);
    else func_0042C348(e, idx, &st, t, f1);
    if (st.ok != 0) switch (count) {
    case 1:
        *o1 = st.x;
        return 1;
    case 2:
        *o1 = st.x;
        *o2 = st.y;
        return 1;
    case 3:
        *o1 = st.x;
        *o2 = st.y;
        *o3 = st.z;
        return 1;
    }
    return 0;
}
