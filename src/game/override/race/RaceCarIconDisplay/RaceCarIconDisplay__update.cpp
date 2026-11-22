#include "types.h"

extern "C" s32 Oscillator__update(s32, f32);
extern "C" float AutomaticFader__update(s32, f32);

/* port: the MIPS calls the fader with f12 still holding the frame time (it is saved in f20 for
   the oscillator after it), which the decomp's one-argument call drops */
extern "C" void RaceCarIconDisplay__update(s32 arg0, f32 fparg0) {
    AutomaticFader__update(arg0 + 0x28, fparg0);
    Oscillator__update(arg0 + 0x44, fparg0);
}
