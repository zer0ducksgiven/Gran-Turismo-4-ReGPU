#include "types.h"

extern "C" void RaceRoundTachometerBase__setScale(char *self, f32 scale, f32 value);

/* port: the MIPS (0x3A9458) hands f12 (scale) and f13 (the value that picks the dial: its texture
   and rev range) untouched to the tachometer; the decomp dropped both, so the dial came out 0-4
   with no red zone instead of PCSX2's 0-6 (GT HD: RaceOnboardPanel::setTachometerScale(float, float)) */
extern "C" void RaceOnboardPanel__setTachometerScale(s32 arg0, f32 scale, f32 value) {
    RaceRoundTachometerBase__setScale((char *)arg0 + 0xC8, scale, value);
}
