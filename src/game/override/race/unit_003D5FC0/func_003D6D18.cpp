#include "types.h"

/* port: the MIPS tail-calls the random generator and leaves its float in f0. The decomp
   returned s32, which dropped the float: the afterfire update (0x3D6D30) then read a stale f0,
   and backfire flames came out with a size of ~28 and a long negative delay (a screen-wide
   orange flash on lift-off). */
extern "C" f32 func_00578598(s32 arg0);

extern "C" f32 func_003D6D18(s32 arg0) {
    return func_00578598(arg0 + 0x68);
}
