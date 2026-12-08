#include "types.h"
#include "grid_ext.h"

/* Push record arg1 (0x30 each at +0xCAB8): cars past six use the grid's overflow storage */
extern "C" s32 func_005F4F58(s32 arg0, s32 arg1) {
    return (s32)gt4_grid_slot((void *)arg0, 0xCAB8, 0x30, arg1);
}
