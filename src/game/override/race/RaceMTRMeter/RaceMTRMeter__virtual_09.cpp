#include "types.h"

extern "C" void Oscillator__update(char *arg0, f32 t);

/* port: the MIPS leaves f12 (the frame time) untouched for the callee; the decomp dropped it */
extern "C" void RaceMTRMeter__virtual_09(char *arg0, f32 t) {
    Oscillator__update(arg0 + 0x4C, t);
}
