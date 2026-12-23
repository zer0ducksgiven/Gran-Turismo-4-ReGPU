#include "types.h"
#include "vspec.h"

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

struct Obj001465D8;
struct RefCounter;

extern "C" void func_0013BDC0(void *, void *);
extern "C" f32 func_001465D8(struct Obj001465D8 *);
extern "C" void func_002FE278(void *, s32);
extern "C" void func_003285A8(RefCounter *);
extern "C" void func_003285F8(RefCounter *);
extern "C" void func_002FC870(void *, s32);
extern "C" void func_0013BD68(void *, s32);

extern "C" f32 func_004729A0(void *units, f32 ps);
extern char PDISTD__UNIT_MANAGER[];

/* GT4 port: the power a script shows. GT4 gives PS and writes the unit of the options (HP) after it; with Vspec on
   it is in that unit, as on the dealers' and event pages (the limits: PowerLimit in src/hal/vspec_script.cpp). */
extern "C" void MCarGarage__getCurrentPower(s32 *arg0, void *arg1) {
    s32 buf0[4];
    s32 buf1[4];
    s32 *p_s2;
    s32 newVal;
    s32 oldVal;
    p_s2 = buf1;
    func_0013BDC0(p_s2, arg1); /* (the original passes it on undeclared) */
    f32 power = func_001465D8((struct Obj001465D8 *)*p_s2);
    if (gt4_vspec_feature("power_limits")) power = func_004729A0(PDISTD__UNIT_MANAGER, power);
    func_002FE278(buf0, (s32)(power + 0x1.0p-1f));
    if (arg0 != buf0) {
        newVal = buf0[0];
        if (newVal != 0) {
            func_003285A8((RefCounter *)newVal);
        }
        oldVal = *arg0;
        if (oldVal != 0) {
            func_003285F8((RefCounter *)oldVal);
        }
        *arg0 = newVal;
    }
    func_002FC870(buf0, 0x2);
    func_0013BD68(p_s2, 0x2);
}
