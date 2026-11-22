#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */
void *memcpy(void *, const void *, unsigned int);

s32 VisionList__getVoronoi(void *, f32, f32, f32);                                /* extern */

struct func_00458208_arg0 {
    char pad0[0x34];
    s32 unk34;
};

u32 func_00458208(struct func_00458208_arg0 *arg0, f32 x, f32 y, f32 z) {
    return (u32) (VisionList__getVoronoi(arg0, x, y, z) - arg0->unk34) >> 4;
}
