#include "types.h"

extern "C" void RaceBase__setAcceleratedTime(void *arg0, f32 arg1); // MIPS: a0 = this (untouched pass-through), f12 = 1.0

extern "C" void RaceLanBattle__virtual_29(void *self) {
    RaceBase__setAcceleratedTime(self, 1.0f);
}
