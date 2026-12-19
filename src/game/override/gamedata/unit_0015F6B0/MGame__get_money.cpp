#include "types.h"

struct Rep {
    s32 len;
    s32 cap;
    s32 ref;
    s32 sel;
};

struct Str {
    char *p;
    char pad[0xC];
};

struct S00659988 {
    const char *name;
};

extern Rep D_00659FA8;
extern "C" void * func_0015F3E0(void *, int);
extern "C" s32 func_0043AF68(s32);
extern "C" void func_0042E6B8(long long, void *, s32);
extern "C" void func_0015F388(void *, s32);
extern "C" char * func_005C2560(Rep *);
extern "C" s32 func_0057F260(void *);
extern "C" void * func_005C2630(void *, s32, s32, void *, s32);
extern "C" void * func_00314B20(void *, void *);
extern "C" void RefCounter__retain(s32);
extern "C" void RefCounter__release(s32);
extern "C" void func_00312318(void *, s32);
extern "C" struct S00659988 * func_005C11A8(...);
extern "C" void func_00326798(void *, s32, s32, const char *);

static inline void str_release(Str *s) {
    Rep *q = (Rep *)(s->p - 0x10);
    if (--q->ref == 0) {
        s32 size = q->cap + 0x10;
        func_00326798(q, size, 4, func_005C11A8(s)->name);
    }
}

extern "C" void MGame__get_money(s32 *arg0, int gt4_p1 = 0) {
    s32 buf0[4 * 8]; /* one buffer: the decomp split it into 8 pieces */
    s32 buf8[4 * 2]; /* one buffer: the decomp split it into 2 pieces */
    Str s10;
    s32 *p_s1;
    Str *p_s3;
    s32 *p_s0;
    s32 newVal;
    s32 oldVal;
    p_s1 = buf8;
    func_0015F3E0(p_s1, gt4_p1);
    func_0042E6B8(func_0043AF68(*(s32 *)((char *)*p_s1 + 0x10) + 0x348), buf0, 0x80);
    func_0015F388(p_s1, 0x2);
    p_s3 = &s10;
    p_s0 = buf0;
    {
        Rep *r = &D_00659FA8;
        char *d;
        if (r->sel != 0) {
            d = func_005C2560(r);
        } else {
            d = (char *)(r + 1);
            r->ref++;
        }
        p_s3->p = d;
    }
    func_005C2630(p_s3, 0, -0x1, p_s0, func_0057F260(p_s0));
    func_00314B20(p_s1, p_s3);
    if (arg0 != p_s1) {
        newVal = *p_s1;
        if (newVal != 0) {
            RefCounter__retain(newVal);
        }
        oldVal = *arg0;
        if (oldVal != 0) {
            RefCounter__release(oldVal);
        }
        *arg0 = newVal;
    }
    func_00312318(p_s1, 0x2);
    str_release(p_s3);
}
