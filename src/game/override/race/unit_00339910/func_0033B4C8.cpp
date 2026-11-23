#include "types.h"

extern "C" float func_0033B438(s32 arg0, s32 arg1, float t);

/* MIPS: f12 is passed through untouched (tail call) */
extern "C" float func_0033B4C8(s32 arg0, float t) {
    return func_0033B438(arg0, 2, t);
}
