/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;

struct Rep {
    s32 len;
    s32 cap;
    s32 ref;
    s32 sel;
};

struct S00659988 {
    const char *name;
};

struct Str {
    char *p;
};

extern "C" Rep D_00659FA8;
extern "C" char D_00697800[];
extern "C" char *func_005C2560(Rep *r);
extern "C" struct S00659988 *func_005C11A8(...);
extern "C" void func_00326798(void *p, s32 size, s32 align, const char *name);
extern "C" s32 func_0020EEA0(void *, Str *);
extern "C" double func_005A2F70(const char *);

static inline void release(Str *s) {
    Rep *q = (Rep *)(s->p - 0x10);
    if (--q->ref == 0) {
        s32 cap = q->cap + 0x10;
        func_00326798(q, cap, 4, func_005C11A8(s)->name);
    }
}

extern "C" s32 func_0020E890(void *self, float *out) {
    struct { Str v; char pad[48]; } s__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Str &s = s__gt4buf.v;
    char *v;
    if (D_00659FA8.sel != 0) {
        v = func_005C2560(&D_00659FA8);
    } else {
        v = (char *)&D_00659FA8 + 0x10;
        D_00659FA8.ref++;
    }
    s.p = v;
    if (func_0020EEA0(self, &s) != 0x101) {
        release(&s);
        return 0;
    }
    Rep *r = (Rep *)(s.p - 0x10);
    const char *a;
    if (r->len == 0) {
        a = D_00697800;
    } else {
        s.p[r->len] = 0;
        a = s.p;
    }
    *out = (float)func_005A2F70(a); /* port: atof returns a double, not an int */
    release(&s);
    return 1;
}
