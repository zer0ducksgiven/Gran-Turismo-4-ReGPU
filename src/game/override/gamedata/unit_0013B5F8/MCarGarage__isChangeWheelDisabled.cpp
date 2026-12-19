#include "types.h"

struct Handle {
    void *p;
    char pad[0xC];
};

struct Dest {
    s32 w[8];
};

extern "C" void func_0013BD68(void *arg0, int arg1);
extern "C" void func_0013BDC0(void *arg0, void *arg1);
extern "C" void *func_00147D80(void *arg0);
extern "C" void *func_00441248(void *arg0);
extern "C" s64 func_004454C0(void *arg0); // MIPS: ld v0 - returns the full 64-bit row id (upper 32 = db tag)
extern "C" int func_00448820(s64 arg0, Dest *dest); // MIPS: a0 is a 64-bit row id
extern "C" s32 func_00448980(Dest *arg0);
extern "C" void HInt__dtor(void *arg0, int arg1);
extern "C" void adhoc__boxInt(void *arg0, int arg1);
extern "C" void RefCounter__retain(void *p);
extern "C" void RefCounter__release(void *p);

static inline void assign(void **dst, Handle *ph) {
    if ((void *)dst != (void *)ph) {
        void *p = ph->p;
        if (p != 0) {
            RefCounter__retain(p);
        }
        if (*dst != 0) {
            RefCounter__release(*dst);
        }
        *dst = p;
    }
}

extern "C" void MCarGarage__isChangeWheelDisabled(void **arg0, void *arg1) {
    struct { Handle v; char pad[96]; } h0__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Handle &h0 = h0__gt4buf.v;
    struct { Dest v; char pad[96]; } d__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Dest &d = d__gt4buf.v;
    Handle h;
    func_0013BDC0(&h0, arg1);
    if (func_00448820(func_004454C0(func_00441248(func_00147D80(h0.p))), &d) != 0) {
        s32 v = func_00448980(&d);
        Handle *ph = &h;
        adhoc__boxInt(ph, v != 0);
        assign(arg0, ph);
        HInt__dtor(ph, 2);
    } else {
        Handle *ph = &h;
        adhoc__boxInt(ph, 0);
        assign(arg0, ph);
        HInt__dtor(ph, 2);
    }
    func_0013BD68(&h0, 2);
}
