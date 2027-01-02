#include "types.h"
#include "campaign.h"
extern "C" void *gt4_coop_dealer_record(void *save, s32 week); /* port: co-op shares the dealers' week (runtime/coop_menu.c) */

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

struct VEntry_58 { s16 delta; s16 index; s32 (*fn)(void *); };
struct VObj_58 { char pad0[4]; VEntry_58 *vtbl; };
static inline s32 vcall_58(char *o) {
    VEntry_58 *e = &((VObj_58 *)o)->vtbl[11];
    return e->fn(o + e->delta);
}
extern "C" void * func_001B1D88(void *, int);
extern "C" s32 func_0043B638(s32, s32, s32);
extern "C" void * func_002FE278(void *, s32);
extern "C" void func_003285A8(s32);
extern "C" void func_003285F8(s32);
extern "C" void func_002FC870(void *, s32);
extern "C" void func_001B1D30(void *, s32);

struct MUsedCar__get_arg3 {
    char pad0[0x4];
    s32 unk4;
};

extern "C" void MUsedCar__get(s32 *arg0, void *arg1, s32 arg2, char **arg3) {
    s32 buf0[4];
    s32 buf1[4];
    s32 *p_s4;
    s32 v_s1;
    s32 v_s0;
    s32 newVal;
    s32 oldVal;
    if (arg2 >= 0x2) {
        p_s4 = buf1;
        func_001B1D88(p_s4, (int)(arg1));
        v_s1 = *(s32 *)((char *)(*p_s4) + 0x10);
        v_s0 = vcall_58((char *)(*(s32 *)(char *)arg3));
        v_s1 = (s32)gt4_coop_dealer_record((void *)v_s1, v_s0);
        func_002FE278(buf0, func_0043B638(v_s1, v_s0, gt4_campaign_used_slot(vcall_58((char *)(((struct MUsedCar__get_arg3 *)arg3)->unk4)))) != 0 /* GT4 port: a campaign offer's own mark */);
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
        func_001B1D30(p_s4, 0x2);
    }
}
