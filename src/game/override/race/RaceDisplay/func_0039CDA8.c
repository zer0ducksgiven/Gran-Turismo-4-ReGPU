/* compiler: ee-gcc2.96-nosib */
#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

s32 AutomaticFader__fadein(void *, f32);                      /* extern */
s32 AutomaticFader__fadeout(void *, f32);                      /* extern */

struct func_0039CDA8_arg0 {
    char pad0[0x34];
    u8 unk34;
};

/* MIPS: f12 (fparg0) is passed through untouched to fadein/fadeout */
void func_0039CDA8(void *arg0, s32 arg1, f32 fparg0) {
    if (((struct func_0039CDA8_arg0 *)arg0)->unk34 == 0) {
        if (arg1 != 0) {
            AutomaticFader__fadein(arg0 + 0xBC, fparg0);
            return;
        }
        AutomaticFader__fadeout(arg0 + 0xBC, fparg0);
    }
}
