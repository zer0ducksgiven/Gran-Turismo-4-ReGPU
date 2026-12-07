/* The movies (libmpeg on the IPU, src/hal/ipu.cpp), as retail's libstream overrides. Spec II addresses. */
#include "../ee_ctx.h"

/* host (src/hal/ipu.cpp) */
extern int gt4_ipu_seek_start_code(void);

/* ---- 0x0053A300 next_start_code [0x00563868] ----
 * Byte-align, then step a byte at a time until the next 24 bits are 00 00 01: two IPU commands a byte,
 * each a round trip to the IPU thread, so skipping a picture's data took about a second and the movie
 * fell behind for good (a picture every second or so). As retail's override, the host steps through
 * the data on hand on the IPU core; the game's own loop finishes the search when that data runs out. */
void f_005397B8(EeCtx *c); /* byte-align [0x00562D20] */
void f_0053A300_t(EeCtx *c);
void f_0053A300(EeCtx *c)
{
    GP(31) = 0x53A314;
    f_005397B8(c);
    if (gt4_ipu_seek_start_code())
        return;
    f_0053A300_t(c);
}
