/* port: a race shared with other copies of the game (runtime/coop.c) runs at real speed: B-spec's
   x2/x3 would step this copy's race two or three times a frame (RaceBase__updatePlay) and run it ahead
   of the others', as GT4's LAN battles keep it at 1 (RaceLanBattle__virtual_29). Playback (run mode 2
   and up) keeps its own fast-forward. */
#include "types.h"

struct Obj {
    char pad[0xCC8];
    u32 unkCC8; /* run mode: 2 and up is playback */
    char pad1[0xD38 - 0xCCC];
    s32 unkD38;
    char pad2[0xD50 - 0xD38 - 4];
    s32 unkD50;
};

extern "C" int gt4_coop_racing(void); /* runtime/coop.c */

extern "C" s32 RaceBase__isAccelarated(Obj *arg0) {
    if (arg0->unkD50 > 0) {
        return 1;
    }
    if (arg0->unkCC8 < 2 && gt4_coop_racing()) /* port */
        return 0;
    return arg0->unkD38;
}
