/* compiler: ee-gcc2.96-nsa-nosib */
/* MQuickWork's playerGridNumber getter (the script attribute MQuickWork.playerGridNumber; nothing native
   calls it): the player's grid slot, kept at the work's +0x4A0.
   GT4 port: grid > 6 cars: the scripts index six-row per-car screens with it (the arcade race intro read a
   missing seventh row), so past the sixth slot they see the last row; func_00111A40 puts the player's name
   in that row. Native readers keep the real slot. */
#include "types.h"
#include "grid_ext.h"
#include "m2c_macros.h"

extern int gt4_coop_trophy_place(int place); /* runtime/coop.c */
extern char D_006187A8[];
s32 func_005C4660(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6) {
    s32 n = M2C_FIELD(*(void **)D_006187A8, s32 *, 0x4A0);
    if (n >= GT4_GRID_GAME && gt4_grid_on())
        n = GT4_GRID_GAME - 1;
    return gt4_coop_trophy_place(n); /* GT4 port: co-op */
}
