#include "types.h"
#include "grid_ext.h"

struct B0034D030 {
    char pad[0xF86C];
    s16 arr[1];
};

extern "C" int DynamicsConductorTraining__getStartPosition(struct B0034D030 *arg0, int arg1) { s16 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    return *(s16 *)gt4_grid_slot(arg0, 0xF86C, 2, arg1); /* GT4 port: grid > 6 cars: xF86C[] overflow */

#undef return
}
