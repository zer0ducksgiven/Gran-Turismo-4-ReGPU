/* port: gt4.ini crash_blur. The race camera's blur time (the strength of a knock, set by func_0037A458 in the
 * bumper view only), which RacePS2Base__render_post_effect asks for: none when the option is off. */
#include "types.h"
extern int gt4_crash_blur(void);

struct func_0037BB48_arg0 {
    char pad0[0x270];
    f32 unk270;
};

f32 func_0037BB48(struct func_0037BB48_arg0 *arg0) {
    return gt4_crash_blur() ? arg0->unk270 : 0.0f;
}
