#include "types.h"
/* GT4 port: the width of a printf-style string in the global font. The EE wrapper loads the font
 * manager into a0 and jumps to func_00490A98(manager, fmt, ...), so the format and its arguments
 * pass through untouched and the width comes back in f0. The decomp returned an int from a
 * one-argument call: its recompiled callers (RaceLapDisplay's "1/2") read no width and placed
 * their right-aligned text half a string to the left. func_00490A98's body, on a va_list. */
#include <stdarg.h>

struct FontManager {
    char p0[0x30];
    s32 f30;
    char p34[0x44 - 0x34];
    s32 f44;
    char p48[0x68 - 0x48];
    s32 f68;
    char p6C[0x78 - 0x6C];
    s32 f78;
};
extern "C" FontManager *PDISTD__global_font_manager;
extern "C" void func_00493C70(void *, void *, s32, s32, va_list);
extern "C" char D_00492ED0[];

extern "C" f32 func_0044DFC8(void *unused, s32 fmt, ...) {
    FontManager *self = PDISTD__global_font_manager;
    f32 r = 0.0f;
    (void)unused;
    if (self->f68 == 0) {
        va_list args;
        va_start(args, fmt);
        s32 t = self->f44;
        self->f30 = 0;
        func_00493C70(self, D_00492ED0, 0, fmt, args);
        va_end(args);
        self->f44 = t;
        self->f78 = 0;
        r = *(f32 *)&self->f30;
    }
    return r;
}
