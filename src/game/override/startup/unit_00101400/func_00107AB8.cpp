#include "types.h"

extern s32 D_006186E4;
extern "C" int gt4_coop_racing(void); /* port: runtime/coop.c */

/* The render loop's picture interval in VBLANKs (PlayStation3::RenderLoopGetFlipCycle). The B-spec Race Monitor's
   x4 sets 4: a picture every 4 VBLANKs, the race stepped 4 times a picture (real time, 15 pictures a second).
   port: a race shared with other copies stays at x1 (RaceBase__isAccelarated), so it keeps a picture every
   VBLANK: at 4 its catch-up made the 3 VBLANKs good as steps of their own, the other cars jumping. */
extern "C" void func_00107AB8(s32 arg0) {
    if (arg0 > 1 && gt4_coop_racing()) /* port */
        arg0 = 1;
    D_006186E4 = arg0;
}
