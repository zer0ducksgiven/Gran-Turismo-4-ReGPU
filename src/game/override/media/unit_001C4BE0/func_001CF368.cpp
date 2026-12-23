/* A replay file's kind of race, by name. GT4 port: a Circuit Experience trial's (src/game/include/rygar.h) */
#include "types.h"
#include "rygar.h"

struct S001CF368 {
    char pad[0x48];
    u16 unk48;
    char pad2[0x140 - 0x4A];
    s8 unk140;
    s8 number;
};

extern "C" s32 RaceBase__getRaceModeKeyString(s32 arg0);
extern "C" char D_00694DC0[];

extern "C" s32 func_001CF368(struct S001CF368 *arg0) {
    if ((arg0->unk48 & 1) != 0) {
        if (const char *trial = gt4_rygar_ce_name(arg0->number)) return (s32)trial;
        return RaceBase__getRaceModeKeyString(arg0->unk140);
    }
    return (s32)D_00694DC0;
}
