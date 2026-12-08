#include "types.h"
#include "grid_ext.h"

extern "C" s32 func_0034C190(s32 arg0, s32 arg1) {
    if (arg1 >= 6 && gt4_grid_on()) /* GT4 port: grid > 6 cars: entrants 6.. live in overflow storage */
        return (s32)gt4_grid_slot((void *)arg0, 0x6698, 0x10A0, arg1);
    return arg0 + (arg1 * 0x10A0) + 0x6698;
}
