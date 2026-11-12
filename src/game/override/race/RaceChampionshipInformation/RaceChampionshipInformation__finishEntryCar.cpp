#include "gt4/RaceChampionshipInformation.h"
typedef int s32;

extern "C" void RaceChampionshipInformation__finishEntryCar_FirstSession(struct RaceChampionshipInformation *arg0, int);
extern "C" void RaceChampionshipInformation__finishEntryCar_Continue(...);

extern "C" void RaceChampionshipInformation__finishEntryCar(struct RaceChampionshipInformation *arg0, int gt4_p1 = 0) {
    if (arg0->unk170 == 0) {
        return RaceChampionshipInformation__finishEntryCar_FirstSession(arg0, gt4_p1);
    }
    RaceChampionshipInformation__finishEntryCar_Continue(arg0, gt4_p1);
}
