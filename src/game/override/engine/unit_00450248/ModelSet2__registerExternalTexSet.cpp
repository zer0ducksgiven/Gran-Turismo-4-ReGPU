#include "types.h"

extern "C" s32 D_008465F0[16];
extern "C" int gt4_on_thread_stack(unsigned address);

/* GT4 port: several callers (car select func_001D5C00, race mirror func_00341068, func_0033DC88, the
   recompiled func_00393D20, wheel blur func_00453E68) fill a one-entry texture descriptor in a stack
   buffer with GSBuffer__getTexture and register it as an external texture set. Models index a set as
   a material table (entry 65 seen), and the slot often outlives the buffer. In PS2 RAM those reads are
   harmless garbage; natively they walk the thread stack and can run off its top (car select crash).
   A stack descriptor is copied into this slot's own zeroed table, so every index stays readable. */
static unsigned long long g_stack_sets[16][0x200 * 5];

extern "C" s32 gt4_external_texset(s32 slot, s32 set) {
    if (set != 0 && gt4_on_thread_stack((unsigned)set)) {
        unsigned long long *t = g_stack_sets[slot];
        const unsigned long long *d = (const unsigned long long *)set;
        for (int i = 0; i < 5; i++)
            t[i] = d[i];
        return (s32)t;
    }
    return set;
}

extern "C" void ModelSet2__registerExternalTexSet(s32 arg0, s32 arg1) {
    if (arg0 < 0x10) {
        D_008465F0[arg0] = gt4_external_texset(arg0, arg1);
    }
}
