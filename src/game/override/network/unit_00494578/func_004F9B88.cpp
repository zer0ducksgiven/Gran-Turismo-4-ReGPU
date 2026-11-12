#include "types.h"

extern "C" s32 func_004F8A68(s32 arg0, int);

extern "C" s32 func_004F9B88(s32 arg0, int gt4_p1 = 0) {
    return func_004F8A68(arg0 + 0xCD8, gt4_p1) != 0;
}
