#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly. */

struct S003A9738;

extern "C" void Oscillator__setWaveform(struct S003A9738 *arg0, f32 fparg0, f32 fparg1);

extern "C" void func_005F84B8(char *arg0, f32 fparg0, f32 fparg1) {
    Oscillator__setWaveform((struct S003A9738 *)(arg0 + 0x34), fparg0, fparg1);
}
