#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

float RaceValueDisplayBase__update(s32);                         /* extern */
void Oscillator__update(s32, f32);                  /* extern */ /* MIPS: f12 (our fparg0) is untouched going into the call */
s32 RacePriusHybridDisplay__update(s32, f32);                    /* extern */

void RacePriusPanel__update(s32 arg0, f32 fparg0) {
    Oscillator__update(arg0 + 0x22C, fparg0);
    RaceValueDisplayBase__update(arg0 + 0x74);
    RaceValueDisplayBase__update(arg0 + 0xE0);
    RacePriusHybridDisplay__update(arg0 + 0x150, fparg0);
}
