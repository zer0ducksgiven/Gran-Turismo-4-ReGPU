#include "types.h"
/* GT4 port: the global font's width of a (non-format) string. The EE wrapper loads the font manager
 * into a0 and jumps to func_00490B38(manager, string), whose f32 comes back in f0; the decomp
 * returned it as an int (see func_0044DFC8). */
struct FontManager;
extern "C" FontManager *PDISTD__global_font_manager;
extern "C" f32 func_00490B38(FontManager *, s32);

extern "C" f32 func_0044DFE8(void *unused, s32 text) {
    (void)unused;
    return func_00490B38(PDISTD__global_font_manager, text);
}
