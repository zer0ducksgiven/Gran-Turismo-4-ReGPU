#include "types.h"

extern "C" void RaceMeterBase__setScale(s32 arg0, f32 fparg0, f32 fparg1); // MIPS: f12/f13 pass through untouched

extern "C" void RaceSimplePanel__setTachometerScale(s32 arg0, f32 fparg0, f32 fparg1) { // MIPS: f12/f13 arrive and are passed on
    RaceMeterBase__setScale(arg0 + 0x100, fparg0, fparg1);
}
