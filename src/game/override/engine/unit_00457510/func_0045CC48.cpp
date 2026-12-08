/* compiler: ee-gcc2.96-no-strict-aliasing */
/* A collision item's word at +0x434. GT4 port: grid > 6 cars: the recompiled AI steering (func_00465078) indexes
   the conductor's six collision items inline by the car's index: cars 6.. are steered to their overflow items. */
#include "types.h"
#include "grid_ext.h"
extern "C" s32 func_0045CC48(char *arg0) {
    return *(s32 *)((char *)gt4_grid_item(arg0) + 0x434);
}
