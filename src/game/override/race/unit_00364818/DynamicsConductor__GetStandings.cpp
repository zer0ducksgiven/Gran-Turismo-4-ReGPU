#include "types.h"
#include "grid_ext.h"

struct B { char pad[0xF8A4]; s32 arr[1]; };

s32 DynamicsConductor__GetStandings(struct B *arg0, s32 arg1) {
    /* GT4 port: grid > 6 cars: order[] past the game's six slots is overflow storage */
    return *(s32 *)gt4_grid_slot(arg0, 0xF8A4, 4, arg1);
}
