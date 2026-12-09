#include "types.h"
#include "grid_ext.h"
extern "C" void *RaceInformation__structor_0(s32 *arg0);
extern "C" s32 func_00444190(s32 arg0);
extern "C" char RaceChampionshipInformation__vtable[];

/* GT4 port: grid > 6 cars: gt4_champ_slots driver slots (6 in the game), the runner allocates for them */
extern "C" void RaceChampionshipInformation__structor_0(void *arg0) {
    RaceInformation__structor_0((s32 *)arg0);
    *(s32 *)((char *)arg0 + 0x12C) = (s32)RaceChampionshipInformation__vtable;

    char *p = (char *)arg0 + 0x180;
    for (s32 i = gt4_champ_slots - 1; i != -1; i--) {
        func_00444190((s32)p);
        p += 0x188;
    }

    *(s32 *)((char *)arg0 + 0x118) = 6;

    char *q = (char *)arg0 + 0x2F0;
    for (s32 j = 0; j < gt4_champ_slots; j++) {
        *(s32 *)(q + 0x8) = 0;
        *(s32 *)(q + 0xC) = 0;
        q += 0x188;
    }

    *(s32 *)((char *)arg0 + 0x170) = 0;
    *(s32 *)((char *)arg0 + 0x174) = 0;
    *(s32 *)((char *)arg0 + 0x178) = 0;
}
