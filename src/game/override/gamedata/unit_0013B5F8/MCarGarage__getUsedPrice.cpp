/* GT4 port: what a car of a challenge run's lot costs (src/hal/run_play.cpp) */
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

extern "C" void func_0013BDC0(void *, void *);
extern "C" s32 gt4_run_price(void);
extern "C" s32 func_00147D80(s32);
extern "C" s32 func_00441128(s32);
extern "C" void func_002FE278(void *, s32);
extern "C" void func_003285A8(s32);
extern "C" void func_003285F8(s32);
extern "C" void func_002FC870(void *, s32);
extern "C" void func_0013BD68(void *, s32);

extern "C" void MCarGarage__getUsedPrice(s32 *arg0, void *self) {
    s32 buf0[4];
    s32 buf1[4];
    s32 *p_s2;
    s32 newVal;
    s32 oldVal;
    p_s2 = buf1;
    func_0013BDC0(p_s2, self);
    s32 ours = gt4_run_price();
    func_002FE278(buf0, ours ? ours : func_00441128(func_00147D80(*p_s2)));
    if (arg0 != buf0) {
        newVal = buf0[0];
        if (newVal != 0) {
            func_003285A8(newVal);
        }
        oldVal = *arg0;
        if (oldVal != 0) {
            func_003285F8(oldVal);
        }
        *arg0 = newVal;
    }
    func_002FC870(buf0, 0x2);
    func_0013BD68(p_s2, 0x2);
}
