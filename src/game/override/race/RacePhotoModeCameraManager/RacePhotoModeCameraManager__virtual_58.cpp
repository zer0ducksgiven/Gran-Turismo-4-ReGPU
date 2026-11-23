#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

void func_0036FD78(s32, f32, f32, f32);                         /* extern */
s32 func_0036FDF0(s32);                         /* extern */

/* MIPS: f12..f14 are passed through untouched to func_0036FD78 */
void RacePhotoModeCameraManager__virtual_58(s32 arg0, f32 fparg0, f32 fparg1, f32 fparg2) {
    s32 temp_s0;

    temp_s0 = arg0 + 0xE28;
    func_0036FD78(temp_s0, fparg0, fparg1, fparg2);
    func_0036FDF0(temp_s0);
}
