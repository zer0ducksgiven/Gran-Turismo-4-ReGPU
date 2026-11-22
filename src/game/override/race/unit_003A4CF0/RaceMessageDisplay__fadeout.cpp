#include "types.h"

extern "C" void AutomaticFader__fadeout(s32 arg0, f32 t);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee; the decomp dropped it */
extern "C" void RaceMessageDisplay__fadeout(s32 arg0, f32 t) {
    AutomaticFader__fadeout(arg0 + 0x54, t);
}
