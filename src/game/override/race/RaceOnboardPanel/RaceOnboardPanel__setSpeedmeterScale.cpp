#include "types.h"

extern "C" void RaceOnboardSpeedmeter__setSpeedScale(s32 arg0, s32 arg1, f32 f);

/* port: the MIPS hands a1 and f12 (the scale) untouched to the speedometer; the decomp dropped f12 */
extern "C" void RaceOnboardPanel__setSpeedmeterScale(s32 arg0, s32 arg1, f32 f) {
    RaceOnboardSpeedmeter__setSpeedScale(arg0 + 0x6C, arg1, f);
}
