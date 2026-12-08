#include "types.h"
#include "grid_ext.h"

f32 func_003F4450(s32 arg0, s32 arg1, s32 arg2) {
    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    return *(f32 *)gt4_grid_pair((void *)arg0, 0xCC14, 4, arg1, arg2);
}
