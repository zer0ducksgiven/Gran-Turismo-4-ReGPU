#include "types.h"

struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *, s32);
};

/* GT4 port: returns the buttons it keeps, as the original does (in v0): GT4's on-screen keyboard (mKeyPressEvent__structor_4)
   and a script's last pad state (MUpdateContext__getLastPadButtonState) use what it returns */
extern "C" s32 func_00250FC0(char *arg0, s32 arg1)
{
    s32 off = arg1 * 4 + 0x20;
    char *base = arg0 + 4;
    s32 *slot = (s32 *)(base + off);
    if (*slot == 0x200000) {
        char *p = *(char **)base;
        VEntry *e = (VEntry *)(p + 0x1D8);
        *slot = e->fn((char *)arg0 + e->delta, arg1);
    }
    return *slot;
}
