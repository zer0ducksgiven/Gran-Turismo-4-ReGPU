#include "types.h"
#include "grid_ext.h"

extern "C" s32 exception__structor_0(s32 arg0, int);
extern "C" void func_0033B800(s32 arg0);

extern "C" s32 RaceChampionshipInformation__createEntry(int gt4_p0 = 0, int gt4_p1 = 0) {
    /* GT4 port: grid > 6 cars: the entry list holds GT4_GRID_MAX pointers (inline buffer at +0x24, so the normal free works) */
    s32 temp_v0 = exception__structor_0(gt4_grid_on() ? 0x24 + 4 * GT4_GRID_MAX : 0x3C, gt4_p1);
    func_0033B800(temp_v0);
    if (gt4_grid_on())
        ((int *)temp_v0)[1] = GT4_GRID_MAX;
    return temp_v0;
}
