/* compiler: ee-gcc2.96-nsa-nosib */
/* MQuickWork's numberOfEntries getter (the script attribute MQuickWork.numberOfEntries; nothing native calls
   it): the quick race's car count, kept at the work's +0x478.
   GT4 port: grid > 6 cars: the scripts lay their per-car screens out for six (the arcade race intro takes
   a widget per entry and read .x of a missing seventh), so they see at most six; the race keeps its own count. */
#include "types.h"
#include "grid_ext.h"
#include "m2c_macros.h"

extern char D_006187A8[];
s32 func_005C4368(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6) {
    s32 n = M2C_FIELD(*(void **)D_006187A8, s32 *, 0x478);
    if (n > GT4_GRID_GAME && gt4_grid_on())
        n = GT4_GRID_GAME;
    return n;
}
