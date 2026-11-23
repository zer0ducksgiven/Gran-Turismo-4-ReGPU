#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

float AutomaticFader__update(s32, f32);                         /* MIPS: f12 (dt) passes through untouched */
s32 RaceMTRMultiFunctionDisplay__update_auto_info(s32, f32);                    /* extern */

void RaceMTRMultiFunctionDisplay__update(s32 arg0, f32 fparg0) {
    AutomaticFader__update(arg0 + 0x20, fparg0);
    RaceMTRMultiFunctionDisplay__update_auto_info(arg0, fparg0);
}
