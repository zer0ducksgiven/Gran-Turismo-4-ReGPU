#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 func_004595C8(s32, f32);                  /* MIPS: f12 (time) is untouched across the call, so it passes through */
s32 func_00459610(s32, f32);                    /* extern */

void RaceCarModel__virtual_32(s32 *arg0, f32 fparg0) {
    func_004595C8(*arg0, fparg0);
    func_00459610(*arg0, fparg0);
}
