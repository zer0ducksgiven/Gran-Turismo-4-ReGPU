#include "types.h"
#include "grid_ext.h"

struct Obj1 {
    char pad[0xF866];
    u8 unkF866;
};

extern "C" unsigned int DynamicsConductorTraining__getLaunchSpeed(char *arg0, s32 arg1) { u8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =


    u8 v = *(u8 *)gt4_grid_slot(arg0, 0xF866, 1, arg1); /* GT4 port: grid > 6 cars: xF866[] overflow */
    arg0 = arg0 + 0xF818;
    if (v == 0) {
        v = *(u8 *)(arg0 + 0x4E);
    }
    return v;

#undef return
}
