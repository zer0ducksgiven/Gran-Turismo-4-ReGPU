/* GT4 port: Vspec: Spec II's roof-always-down MX-5 counts as a convertible here, so GT Mode's halls take it (sureNoOpenModel);
   the race still loads its open model by the table's own value (src/hal/vspec.cpp, gt4_vspec_open_type) */
#include "vspec.h"
#include "types.h"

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

union U {
    Str s;
    s32 h[4];
};

struct VEntry {
    short delta;
    short index;
    void (*fn)(void *, void *);
};

/* Layout backed by include/gt4/hObject.h and bastring.h:
 *   VObj: HObjectHeader vtable slot 3 (0x18 / 8) is toString(Str *) const
 *   Rep: GCC 2.96 basic_string header at p - sizeof(Rep)
 */
struct VObj {
    char pad0[4];
    VEntry *vtbl;
};

extern char D_0068E7F8[];

extern "C" struct S00659988 *func_005C11A8(...);
extern "C" void func_00326798(void *p, s32 size, s32 align, const char *name);
extern "C" int func_004487D8(const char *arg0, s32 *dest);
extern "C" unsigned char func_00448968(s32 *arg0);
extern "C" void func_002FE278(void *arg0, s32 arg1);
extern "C" void func_002FC870(void *arg0, int arg1);
extern "C" void func_003285A8(s32 arg0);
extern "C" void func_003285F8(s32 arg0);

static inline void vcall(void *ret, VObj *o) {
    VEntry *e = &o->vtbl[3];
    e->fn(ret, (char *)o + e->delta);
}

static inline const char *c_str(Str *s) {
    s32 len = ((Rep *)s->p)[-1].len;
    if (len == 0) {
        return D_0068E7F8;
    }
    s->p[len] = 0;
    return s->p;
}

static inline void release(Str *s) {
    Rep *q = (Rep *)s->p - 1;
    if (--q->ref == 0) {
        s32 cap = q->cap + 0x10;
        func_00326798(q, cap, 4, func_005C11A8(s)->name);
    }
}

extern "C" void MCarData__GetOpenModelType(s32 *arg0, s32 arg1, VObj **arg2) {
    if (arg1 > 0) {
        s32 dest[8];
        U u;
        U *pu;
        s32 newVal;
        s32 oldVal;
        s32 found;

        pu = &u;
        vcall(pu, *arg2);
        found = func_004487D8(c_str(&pu->s), dest);
        release(&pu->s);
        if (found != 0) {
            func_002FE278(pu, gt4_vspec_open_type(c_str(&pu->s), func_00448968(dest)));
            if (arg0 != pu->h) {
                newVal = pu->h[0];
                if (newVal != 0) {
                    func_003285A8(newVal);
                }
                oldVal = *arg0;
                if (oldVal != 0) {
                    func_003285F8(oldVal);
                }
                *arg0 = newVal;
            }
            func_002FC870(pu, 2);
        } else {
            func_002FE278(pu, 0);
            if (arg0 != pu->h) {
                newVal = pu->h[0];
                if (newVal != 0) {
                    func_003285A8(newVal);
                }
                oldVal = *arg0;
                if (oldVal != 0) {
                    func_003285F8(oldVal);
                }
                *arg0 = newVal;
            }
            func_002FC870(pu, 2);
        }
    }
}
