#include "types.h"
#define NULL 0
typedef struct { float f; } gt4_va_f32_t; /* a float through `...`: 4 bytes, not a double */
static inline gt4_va_f32_t gt4_va_f32(float f) { gt4_va_f32_t r; r.f = f; return r; }
void *memcpy(void *, const void *, unsigned int);

s32 func_00102A48(s32);                         /* extern */
s32 func_00104150(...);                            /* extern */
s32 func_0010AE40(s32, f32);                        /* extern */

void func_00104368(s32 arg0, s32 arg1, f32 fparg0) {
    func_00104150(arg0, arg1, gt4_va_f32(fparg0));
    if (func_0010AE40(arg0 + 0x30, fparg0) != 0) {
        func_00102A48(arg1);
    }
}
