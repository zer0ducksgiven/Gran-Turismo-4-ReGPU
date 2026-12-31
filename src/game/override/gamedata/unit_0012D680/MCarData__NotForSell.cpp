#include "types.h"
#include "campaign.h"
#include "vspec.h"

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
extern "C" s32 func_004489A0(void *arg0, s32 arg1);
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

extern "C" void MCarData__NotForSell(s32 *arg0, s32 arg1, VObj **arg2) {
    if (arg1 > 0) {
        s32 dest[8];
        U u;
        U *pu;
        s32 newVal;
        s32 oldVal;

        pu = &u;
        vcall(pu, *arg2);
        func_004487D8(c_str(&pu->s), dest);
        /* GT4 port: a car a campaign's counter gives a price is for sale there, and a prize car once it is earned with Vspec */
        const s32 nfs = gt4_campaign_not_for_sale(c_str(&pu->s), func_004489A0(dest, 0) != 0 && gt4_vspec_prize_price(c_str(&pu->s)) <= 0);
        release(&pu->s);
        func_002FE278(pu, nfs);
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
