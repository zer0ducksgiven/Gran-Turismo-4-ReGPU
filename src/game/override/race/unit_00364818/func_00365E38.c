#include "types.h"
#include "grid_ext.h"
void *memcpy(void *, const void *, unsigned int);

s32 func_005A48D8(s32, s32, s32);       /* extern */

void func_00365E38(s32 arg0) {
    func_005A48D8(arg0 + 0xCCC8, 0, 0x24);
    func_005A48D8(arg0 + 0xCCEC, 0, 0x90);
    if (gt4_grid_on()) {
        /* GT4 port: grid > 6 cars: the N x N copies of the two tables */
        func_005A48D8((s32)gt4_grid_pair((void *)arg0, 0xCCC8, 1, 0, 0), 0, GT4_GRID_MAX * GT4_GRID_MAX);
        func_005A48D8((s32)gt4_grid_pair((void *)arg0, 0xCCEC, 4, 0, 0), 0, 4 * GT4_GRID_MAX * GT4_GRID_MAX);
    }
}
