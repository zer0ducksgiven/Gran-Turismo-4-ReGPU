/* port: in a race shared with other copies of the game the speed stays 1 (RaceBase__isAccelarated) */
#include "gt4/RaceBase.h"
typedef int s32;
typedef float f32;

extern "C" int gt4_coop_racing(void); /* runtime/coop.c */
extern "C" void gt4_dbg(const char *, ...);

extern "C" void RaceBase__setAcceleratedTime(struct RaceBase *arg0, f32 fparg0) {
    s32 var_v0 = 1;
    if (fparg0 != 1.0f) { /* port */
        static unsigned asked = 0;
        const int shared = gt4_coop_racing();
        if (asked++ % 600 == 0) /* (B-spec asks again and again once its speed button has been pressed) */
            gt4_dbg("race: speed x%d asked for%s (%u times)", (int)(fparg0 + 0.5f), shared ? ", kept at x1 (a shared race)" : "", asked);
        if (shared)
            fparg0 = 1.0f;
    }
    if (fparg0 == 1.0f) {
        var_v0 = 0;
    }
    arg0->unkD38 = var_v0;
    arg0->unkD3C = fparg0;
}
