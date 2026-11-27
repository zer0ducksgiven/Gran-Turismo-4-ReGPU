#include "types.h"

struct Obj {
    char pad[0x60E];
    u16 unk60E;
};

extern "C" int gt4port_phys_tick; /* func_0034DB30 */

extern "C" u16 func_0035FC68(Obj *arg0) {
    u16 temp_v1 = arg0->unk60E;
    u16 nz = 0 < temp_v1;
    if (gt4port_phys_tick == 0) /* port: counts 60 Hz frames: only the first physics tick counts down */
        arg0->unk60E = (u16)(temp_v1 - nz);
    return temp_v1;
}
