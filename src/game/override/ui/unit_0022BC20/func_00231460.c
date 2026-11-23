#include "types.h"
void *memcpy(void *, const void *, unsigned int);
extern int gt4_mouse_pointer_wanted(void); /* host: the PC mouse is in use */

struct func_00231460_arg0 {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
};

/* The rect of the widget being drawn (the root's stack entry at +0x1D00: rect x, y, w, h, then the
 * 3x3 matrix it draws with), for the clip test, the clip push and the pointer's hit test.
 *
 * Port: the rect is unscaled, so a scaled widget (the mouse's zoomed-out GT Mode map,
 * src/game/override/ui/mScrollWindow/func_002D3610.c) is culled and clipped where it would be at
 * full size. While the PC mouse is in use a scaled, unrotated widget's rect comes from its matrix.
 * Faces still draw at the unscaled size (func_00231420/func_00231440), which the matrix scales. */
void *func_00231460(struct func_00231460_arg0 *arg0, void *arg1) {
    const f32 *e = (const f32 *)((char *)arg1 + *(s32 *)((char *)arg1 + 0x1D00) * 0x38 + 0x720);
    const f32 *m = e + 4;

    arg0->unk0 = e[0];
    arg0->unk4 = e[1];
    arg0->unk8 = e[2];
    arg0->unkC = e[3];
    if ((m[0] != 1.0f || m[4] != 1.0f) && m[1] == 0.0f && m[3] == 0.0f && gt4_mouse_pointer_wanted()) {
        arg0->unk0 = m[6];
        arg0->unk4 = m[7];
        arg0->unk8 = e[2] * m[0];
        arg0->unkC = e[3] * m[4];
    }
    return arg0;
}
