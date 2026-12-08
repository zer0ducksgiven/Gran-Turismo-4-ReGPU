#include "types.h"
#include "grid_ext.h"
#include "m2c_macros.h"

struct func_0034C1C8_arg0 {
    void *unk0;
    char pad4[0xF89C];
    s32 unkF8A0;
};

s32 DynamicsConductor__GetCountDown(void *arg0, s32 arg1) {
    s32 var_a2;

    var_a2 = M2C_FIELD(((struct func_0034C1C8_arg0 *)arg0)->unk0, s32 *, 0xBC);
    if ((arg1 >= 0) && (arg1 < ((struct func_0034C1C8_arg0 *)arg0)->unkF8A0)) {
        /* GT4 port: grid > 6 cars: countdown[] past the game's six slots is overflow storage */
        var_a2 += *(s32 *)gt4_grid_slot(arg0, 0xCBFC, 4, arg1);
    }
    return var_a2;
}
