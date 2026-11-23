#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);
#include "m2c_macros.h"

f32 func_0057D380(f32); /* MIPS: reads only f12 (a1..t3 are leftovers) */

/* MIPS: a0 = arg0, f12 = fparg0; the decomp's seven extra int params shifted fparg0 to the 9th stack slot */
void func_0036F540(void *arg0, f32 fparg0) {
    M2C_FIELD(arg0, s32 *, 0) = (s32) ((M2C_FIELD(arg0, f32 *, 0x14) * 0x1.4000000000000p+3f) / (0x1.0000000000000p+1f * func_0057D380((fparg0 * 0x1.0000000000000p-1f * 0x1.921fb40000000p+1f) / 0x1.6800000000000p+7f)));
}
