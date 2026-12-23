#include "rygar.h"
extern int D_00621CB4;
extern "C" const char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *);

void Serialize__setOrganization(int arg0) {
    D_00621CB4 = arg0;
    /* GT4 port (Rygar Edition): RaceBase::initialize begins here, before the course is loaded */
    void *spec = arg0 ? *(void **)(arg0 + 0x70) : 0;
    gt4_rygar_ce_race(spec ? SPEC_DATABASE__RaceSpec__getRaceLabel(spec) : 0);
}
