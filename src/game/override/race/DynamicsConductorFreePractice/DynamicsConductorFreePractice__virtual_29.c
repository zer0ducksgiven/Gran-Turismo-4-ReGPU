#include "types.h"
extern int gt4port_start_used; /* GT4 port: Z-tune's question (runtime/solo_start.c): 0 GT4's own, 1 rolling, 2 standing */
void DynamicsConductorFreePractice__virtual_29(s32 arg0, s32 arg1, s32 *arg2, s32 *arg3, s32 *arg4) {
    if (arg1 == 0 && gt4port_start_used == 2) { /* GT4 port: on the grid, at its first place */
        *arg2 = 0;
        *arg3 = 0;
        *arg4 = 0;
        return;
    }
    if (arg1 == 0 && gt4port_start_used == 1) { /* GT4 port: at the head of the others' file, driven for its first three seconds as in a time trial */
        *arg2 = 3;
        *arg3 = -0x12C;
        *arg4 = 0x78;
        return;
    }
    if (arg1 == 0) {
        *arg2 = 6;
        *arg3 = 0;
        *arg4 = 0;
        return;
    }
    *arg2 = 5;
    *arg3 = -((arg1 * 0xC8) + 0x12C);
    *arg4 = 0x78;
}
