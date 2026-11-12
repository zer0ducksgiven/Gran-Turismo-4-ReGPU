#include "types.h"

extern "C" int func_005A6AB0(s32 arg0, const char *arg1, int);

extern "C" int func_0055F490(void *unused, s32 arg1, int gt4_p2 = 0) {
    return func_005A6AB0(arg1, "unknown", gt4_p2);
}
