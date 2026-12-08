#include "types.h"
#include "grid_ext.h"

/* Car data arg1 (0x1100 each at +0x98): cars past six use the grid's overflow storage */
extern "C" s32 func_005F4E88(s32 arg0, s32 arg1) {
    return (s32)gt4_grid_slot((void *)arg0, 0x98, 0x1100, arg1);
}
