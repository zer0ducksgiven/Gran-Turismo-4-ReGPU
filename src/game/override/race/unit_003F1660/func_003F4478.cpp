#include "types.h"
#include "grid_ext.h"

extern "C" void * func_005A48D8(void *arg0, s32 arg1, u32 arg2);

extern "C" void * func_003F4478(char *arg0) {
    if (gt4_grid_on()) /* GT4 port: grid > 6 cars: the N x N copy of the table */
        func_005A48D8(gt4_grid_pair(arg0, 0xCC14, 4, 0, 0), 0, 4 * GT4_GRID_MAX * GT4_GRID_MAX);
    return func_005A48D8(arg0 + 0xCC14, 0, 0x90);
}
