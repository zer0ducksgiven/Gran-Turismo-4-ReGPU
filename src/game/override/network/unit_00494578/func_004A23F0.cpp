#include "types.h"

extern "C" s32 func_004A0F68(s32 arg0, int, int);

extern "C" s32 func_004A23F0(int gt4_a0, int gt4_a1, int gt4_a2) {
    func_004A0F68(1, 0, gt4_a2);
    return func_004A0F68(2, 0, gt4_a2);
}
