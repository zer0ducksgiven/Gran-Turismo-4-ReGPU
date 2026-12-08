/* Spec II's race display mode on PC.
 *
 * The Options' video setting (480p / 1080i, kept at options +0x1718: 0 normal, 1 480p, 2 1080i, 3 the
 * fourth choice) only reaches the display in a race: 0x00312630 asks the GS display object for a
 * 640x448 progressive frame (480p) or a 1080i one. The menus stay as booted.
 *
 * On PS2 that gave full-height pictures. Here the render scale already gives far more lines than the
 * window has, so 480p only doubles the GPU work: about 2x the draws and target size (82 fps against
 * 105 at Fuji, scale 6, 1080p, the user's card). GT4 PC, whose card has normal, is the yardstick.
 *
 * So the race reads the setting as normal while these run; the setting itself (and the save) keeps
 * the player's choice. GT4S_VIDEO_NATIVE=1 restores the PS2's 480p/1080i races.
 *   0x00312620 is the display normal (a0 options)
 *   0x00312630 set the race display (a0 options, a1 force)
 *   0x00312780 set the normal display, returns "was not normal" (a0 options) [0x00436740]
 */
#include "../ee_ctx.h"

extern int gt4_envflag(const char *name);

static int Native(void)
{
    static int native = -1;
    if (native < 0)
        native = gt4_envflag("GT4S_VIDEO_NATIVE");
    return native;
}

/* run fn with the options' video setting read as normal, then put the player's choice back */
static void AsNormal(EeCtx *c, void (*fn)(EeCtx *))
{
    uint32_t *const mode = (uint32_t *)E_PTR(G32(4) + 0x1718);
    const uint32_t keep = *mode;
    if (Native() || keep == 0) {
        fn(c);
        return;
    }
    *mode = 0;
    fn(c);
    *mode = keep;
}

void f_00312620_t(EeCtx *c);
void f_00312620(EeCtx *c) { AsNormal(c, f_00312620_t); }

void f_00312630_t(EeCtx *c);
void f_00312630(EeCtx *c) { AsNormal(c, f_00312630_t); }

void f_00312780_t(EeCtx *c);
void f_00312780(EeCtx *c) { AsNormal(c, f_00312780_t); }
