#include "types.h"
#include "rygar.h"

extern s32 func_005A2F88(s32 a0);

extern "C" s32 RaceBase__getLicenseSubNumber(s32 arg0) {
    /* GT4 port (Rygar Edition): see RaceBase__getLicenseSubMode */
    if (int trial = gt4_rygar_ce_kind((const char *)arg0)) return trial == 1 ? 1 : 3;
    if (!arg0) return -1; /* GT4 port: as there */
    return func_005A2F88(arg0 + 5);
}
