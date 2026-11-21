/* compiler: ee-gcc2.96-no-strict-aliasing */
struct St { int a; char *b; int c; int d; };
struct Ent { int p0; short x, y, z; int p1; };
struct Tab { char p[0x10]; char *ents; char p2[8]; Ent *e; };
struct A { int f0; Tab *f4; };
extern char D_00686690[];
extern "C" int func_0042A220(A *self, int idx);
extern "C" int func_0042C300__gt4ford(char *, int, float, St *) __asm__("_func_0042C300"); /* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */
static inline int func_0042C300(char * gt4_f0, int gt4_f1, St * gt4_f2, float gt4_f3) { return func_0042C300__gt4ford(gt4_f0, gt4_f1, gt4_f3, gt4_f2); }
extern "C" int func_0042C348(char *e, int i, St *s, float t, float u);

extern "C" int func_00429640(A *self, int arg1, int arg2) {
    struct { St v; char pad[48]; } st__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    St &st = st__gt4buf.v;
    int result = 0;
    int sel;
    if (self->f0 == 0) return 0;
    if (self->f4 == 0) return 0;
    if (func_0042A220(self, arg1) == 1) goto found;
fail:
    return 0;
found:
    {
        {
            Tab *t = self->f4;
            Ent *e = (Ent *)(arg1 * 0x10 + (int)t->e);
            int y = e->y;
            int table = e->x;
            int a0 = e->z;
            if (y >= 0) {
                arg1 = y;
                sel = 1;
            } else {
                if (a0 < 0) goto fail;
                arg1 = a0;
                sel = 0;
            }
            char *ent = t->ents + table * 0x10;
            st.a = 0;
            st.b = D_00686690;
            st.c = self->f0;
            st.d = arg2;
            if (sel) func_0042C300(ent, arg1, &st, 0.0f);
            else func_0042C348(ent, arg1, &st, 0.0f, 0.0f);
            return 1;
        }
        return 0;
    }
    return result;
}
