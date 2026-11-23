#define GT4_DECLS
#include "gt4/mWidget.h"
#include "types.h"
void *memcpy(void *, const void *, unsigned int);

s32 func_00235C00(s32);                             /* extern */
long long func_00266088(s32);                             /* extern */
s32 func_002D3430(void *, s32, s32, s32);       /* extern */
void func_00230EC0(s32, f32 *, f32 *);
void func_0025B430(s32, f32 *, f32 *);
void func_0025B500(s32, f32 *, f32 *, f32 *, f32 *);
void func_0025BAA0(s32, f32 *, f32 *, f32 *, f32 *);
extern int gt4_mouse_mode(void); /* host: the mouse moved since the last key or pad button */

struct func_002D3610_arg0 {
    char pad0[0xBC];
    s32 unkBC;
    s32 unkC0;
};

/* Port: with the PC mouse, hovering focuses the widget under the pointer, and following that focus
 * would scroll the content (the GT Mode map) out from under it. In mouse mode the content scrolls
 * only while the pointer is near the scroll area's edges instead, like a PC map. */
static s32 MouseEdgeScroll(struct func_002D3610_arg0 *arg0, s32 root, f32 *outX, f32 *outY) {
    f32 px, py, rx, ry, rw, rh, cx, cy, cw, ch, curX, curY;
    f32 edgeX, edgeY, dx = 0.0f, dy = 0.0f, tx, ty;

    if (arg0->unkC0 == 0)
        return 0;
    func_00230EC0(root, &px, &py);
    func_0025BAA0(arg0->unkBC, &rx, &ry, &rw, &rh);
    func_0025B500(arg0->unkC0, &cx, &cy, &cw, &ch);
    func_0025B430(arg0->unkC0, &curX, &curY);
    if (px < rx || py < ry || px > rx + rw || py > ry + rh)
        return 0;
    edgeX = rw * 0.12f;
    edgeY = rh * 0.12f;
    if (px < rx + edgeX)
        dx = px - (rx + edgeX);
    else if (px > rx + rw - edgeX)
        dx = px - (rx + rw - edgeX);
    if (py < ry + edgeY)
        dy = py - (ry + edgeY);
    else if (py > ry + rh - edgeY)
        dy = py - (ry + rh - edgeY);
    tx = curX - dx * 2.0f;
    ty = curY - dy * 2.0f;
    if (tx < rw - cw)
        tx = rw - cw;
    if (tx > 0.0f)
        tx = 0.0f;
    if (ty < rh - ch)
        ty = rh - ch;
    if (ty > 0.0f)
        ty = 0.0f;
    *outX = tx;
    *outY = ty;
    return 1;
}

s32 func_002D3610(struct func_002D3610_arg0 *arg0, s32 arg1, s32 arg2) {
    s32 temp_v0;
    s32 temp_v0_2;

    if (func_00266088(arg0->unkBC) != 0) {
        temp_v0 = mWidget__getRootWindow(arg0);
        if (temp_v0 != 0) {
            if (gt4_mouse_mode())
                return MouseEdgeScroll(arg0, temp_v0, (f32 *)arg1, (f32 *)arg2);
            temp_v0_2 = func_00235C00(temp_v0);
            if (temp_v0_2 != 0) {
                func_002D3430(arg0, temp_v0_2, arg1, arg2);
                return 1;
            }
        }
    }
    return 0;
}
