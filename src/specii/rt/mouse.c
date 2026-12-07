/* The PC mouse in the beta's UI: retail's mouse hooks (src/game/runtime/input_natives.c,
 * ui_natives.c, ui_rootwindow.c and the race menu / scroll window / USB mouse overrides) as wrappers
 * around the translated beta functions. Beta addresses and offsets; the retail ones they stand for are
 * in the comments. The host side is the same as retail's (src/host/presenter.cpp, hal/iop_pad.cpp).
 *
 * The beta's root window (retail offsets in brackets):
 *   +0x1D40 pointer shown [0x1D48], set by the page (0x003A90A8)
 *   +0x1D48 free pointer: the pointer moves and hit-tests only while it is set, else it follows the
 *           focus [retail's lock 0x1D40, the other way round]; from the page's flags (0x003A84A8)
 *   +0x1D38 glide to the focus pending [0x1D40 set by 0x00230CF8]
 *   +0x1CF0 the cursor's model [0x1D08]; +0x6F8 the cursor's bounds {x, y, w, h} [0x710]
 *   +0x1D1C / +0x1D28 the cursor x / y [0x6F4 / 0x700]; +0x88 the widget under it, +0xFC (root) focus
 * Widgets: +4 vtable, +0x3C parent, +0x44 next sibling, +0xBC first child, +0xAC flags (bit 12
 * hidden, (flags & 0xF) >> 3 greyed out); vtable onKeyPress fn at +0x2E4 [0x244]. */
#include "../ee_ctx.h"

extern int gt4_envflag(const char *name);
extern void gt4_dbg(const char *fmt, ...);

/* host (src/host/presenter.cpp) */
extern int gt4_mouse_moved(float *u, float *v);
extern void gt4_mouse_pointer_shown(void);
extern void gt4_mouse_native_click(int native);
extern int gt4_mouse_left_held(void);
extern void gt4_pad_tap_cross(void);
extern int gt4_mouse_pointer_wanted(void);
extern int gt4_mouse_mode(void);
extern int gt4_mouse_ui_buttons(void);
extern int gt4_race_menu_mouse(float *x, float *y);
extern void gt4_race_menu_over(int over);

#define R32(a) (*(uint32_t *)E_PTR(a))
#define RF(a)  (*(float *)E_PTR(a))

enum {
    kShown = 0x1D40, kFree = 0x1D48, kGlide = 0x1D38, kCursorModel = 0x1CF0, kBounds = 0x6F8,
    kCursorX = 0x1D1C, kCursorY = 0x1D28, kCursorAngle = 0x6F4,
    kParent = 0x3C, kNext = 0x44, kFirstChild = 0xBC, kFlags = 0xAC,
};
#define kSelectBoxKeys  0x00445300u /* mSelectBox::onKeyPress [0x002DAD18] */
#define kOptionMenuKeys 0x00434088u /* mOptionMenu's [0x002C95E8] */

static int g_log = -1;
static int Log(void)
{
    if (g_log < 0)
        g_log = gt4_envflag("GT4_MOUSE_LOG");
    return g_log;
}

/* A call into the game: the context saved round it, as rt/specii_rt.c's host callbacks do */
static uint32_t Call(EeCtx *c, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, float f12, float f13)
{
    EeCtx save;
    __builtin_memcpy(&save, c, sizeof save);
    GP(4) = SX(a0);
    GP(5) = SX(a1);
    GP(6) = SX(a2);
    GP(7) = SX(a3);
    __builtin_memcpy(&c->f[12], &f12, 4);
    __builtin_memcpy(&c->f[13], &f13, 4);
    GP(29) = SX((G32(29) - 0x200u) & ~15u);
    GP(31) = 0;
    gt4s_call(c, fn);
    const uint32_t v0 = G32(2);
    __builtin_memcpy(c, &save, sizeof save);
    return v0;
}
#define CALL(c, fn, ...) Call(c, fn, __VA_ARGS__)

static uint32_t KeyHandler(uint32_t w) { return R32(R32(w + 4) + 0x2E4); }
static int Hidden(uint32_t w) { return (R32(w + kFlags) >> 12) & 1; }
static int Greyed(uint32_t w) { return (R32(w + kFlags) & 0xF) >> 3; }

/* The window the pointer lives on (the scroll window's edge scroll reads it) */
static uint32_t g_pointerWindow;

/* Whether the PC mouse's pointer is up on this window: the page shows it, or the mouse is in use */
static int PointerUp(uint32_t win)
{
    return R32(win + kShown) || gt4_mouse_pointer_wanted();
}

/* ---- 0x0051DB70 the USB mouse's report [0x005534E0] (a0: the 24-byte result, a1: the mouse) ----
 * No USB mouse reaches the game, so the PC mouse stands in while the UI shows its pointer: its left
 * button goes here (ok +0, buttons +0x14). The pointer is placed directly (0x003C8248 below), so dx/dy
 * stay 0. Only a click on a widget with its own button handler goes here (0x003C8248 below). */
void f_0051DB70_t(EeCtx *c);
void f_0051DB70(EeCtx *c)
{
    const uint32_t out = G32(4);
    f_0051DB70_t(c);
    const int buttons = gt4_mouse_ui_buttons();
    if (buttons >= 0) {
        R32(out) = 1;
        R32(out + 0x14) = (uint32_t)buttons;
    }
}

/* The PC mouse's hover moves the highlight, as the keys do: a row of a select box or of an open
 * dropdown becomes its current row; any other widget takes the focus of its window. A click then
 * confirms what the hover chose. [input_natives.c HoverFocus] */
static void HoverFocus(EeCtx *c, uint32_t win, uint32_t w)
{
    const uint32_t parent = R32(w + kParent);
    for (uint32_t a = parent; a; a = R32(a + kParent))
        if (KeyHandler(a) == kOptionMenuKeys) {
            const uint32_t rows = R32(a + 0xE0); /* [0xC4] */
            uint32_t row = w, k;
            int index = 0;
            if (!R32(a + 0x118) || !rows) /* popup open [0xFC] */
                break;
            while (row && R32(row + kParent) != rows)
                row = R32(row + kParent);
            if (!row || Hidden(row) || Greyed(row))
                break;
            for (k = R32(rows + kFirstChild); k && k != row; k = R32(k + kNext))
                if (!Hidden(k))
                    index++;
            if (k)
                CALL(c, 0x0052C0F0u, a + 0xF4, (uint32_t)index, 0, 0, 0, 0); /* the index [0xD8] */
            break;
        }
    if (parent && KeyHandler(parent) == kSelectBoxKeys) {
        int index = 0;
        uint32_t k;
        for (k = R32(parent + kFirstChild); k && k != w; k = R32(k + kNext))
            index++;
        if (k && (int)R32(parent + 0xE0) != index) /* its row [0xBC] */
            CALL(c, 0x00445658u, parent, win, (uint32_t)index, 0, 0, 0); /* moveIndex [0x002DB080] */
        return;
    }
    {
        const uint32_t root = CALL(c, 0x003D7BB8u, w, 0, 0, 0, 0, 0); /* getRootWindow */
        if (root)
            CALL(c, 0x003AED90u, root, w, 0, 0, 0, 0); /* focus it [0x00235C80] */
        if (Log())
            gt4_dbg("mouse: hover %08X in %08X: root %08X focus %08X", w, win, root,
                    root ? CALL(c, 0x003AED10u, root, 0, 0, 0, 0, 0) : 0);
    }
}

/* ---- 0x003C8248 a window's pointer input [0x00252A50] (a0: UI root, a1: pad, a2: window) ----
 * The PC mouse points the cursor directly (the PS2's only moves by the USB mouse's deltas). The
 * window's own hit test then marks the widget under it. */
void f_003C8248_t(EeCtx *c);
void f_003C8248(EeCtx *c)
{
    const uint32_t win = G32(6);
    static uint32_t hovered;
    g_pointerWindow = win;
    if (PointerUp(win)) {
        float u, v;
        static int held;
        const int now = gt4_mouse_left_held();
        const uint32_t pw = CALL(c, 0x003A7C88u, win, 0, 0, 0, 0, 0); /* under the pointer [0x0022F350] */
        gt4_mouse_pointer_shown();
        if (pw && pw != hovered && gt4_mouse_mode())
            HoverFocus(c, win, pw);
        hovered = pw;
        /* A widget that does nothing on a mouse click of its own (its button release is mWidget's:
         * 0x003D3660 at vtable +0x2FC [0x25C], the license icons, list rows) gets a Cross tap when the
         * left button comes up over it, instead of the UI's mouse press: the beta's pointer code turns
         * that press into a Return key at once, and a page the Return opens takes the release, which
         * left this window grabbing the widget (its hit test then stuck on it). Widgets with their own
         * release handler (buttons) get the UI's mouse press and release. [input_natives.c] */
        {
            const int plain = pw && R32(R32(pw + 4) + 0x2FC) == 0x003D3660u;
            if (held && !now && plain)
                gt4_pad_tap_cross();
            else if (held && !now && !pw && !CALL(c, 0x003A7B90u, win, 0, 0, 0, 0, 0))
                gt4_pad_tap_cross(); /* nothing under the pointer and nothing focused: the page reads the pad */
            gt4_mouse_native_click(pw && !plain);
            /* a grab still there a frame after the release (the release went to another window) */
            if (!held && !now && gt4_mouse_mode() && CALL(c, 0x003A7A98u, win, 0, 0, 0, 0, 0))
                CALL(c, 0x003A7B18u, win, 0, 0, 0, 0, 0);
            held = now;
        }
        if (gt4_mouse_moved(&u, &v)) {
            const uint32_t b = win + kBounds;
            const uint32_t was = R32(win + kFree);
            R32(win + kFree) = 1; /* placed on any page, as the USB mouse's deltas place it on free ones */
            CALL(c, 0x003A9AD0u, win, 0, 0, 0, RF(b) + u * RF(b + 8), RF(b + 4) + v * RF(b + 12)); /* [0x00230ED8] */
            R32(win + kFree) = was;
            if (Log())
                gt4_dbg("mouse: win %08X shown %u free %u model %08X cursor %.1f,%.1f under %08X",
                        win, R32(win + kShown), was, R32(win + kCursorModel), RF(win + kCursorX), RF(win + kCursorY), pw);
        }
    } else
        hovered = 0;
    f_003C8248_t(c);
}

/* ---- 0x003A8888 the root window's frame [0x0022FFD0] (a0: the root window) ----
 * While the PC mouse is in use the pointer shows on every screen with a cursor model, and the pointer
 * is free there (it hit-tests the widgets under it instead of following the focus). */
void f_003A8888_t(EeCtx *c);
void f_003A8888(EeCtx *c)
{
    const uint32_t win = G32(4);
    if (!gt4_mouse_mode() || !R32(win + kCursorModel)) {
        f_003A8888_t(c);
        return;
    }
    const uint32_t shown = R32(win + kShown), freed = R32(win + kFree);
    static int frames = -1;
    if (frames < 0)
        frames = gt4_envflag("GT4_MOUSE_LOG_FRAMES");
    R32(win + kShown) = 1;
    R32(win + kFree) = 1;
    /* the arrow keeps the tilt it rests at on the PS2 (-22.5 degrees, as the focus glide leaves it on
       the menus); the game only eases to the glide's angle (+0x1D2C) at the end of the glide that mouse
       mode skips, and some pages aim it at 0, upright. The drawn angle is +0x6F4 [sz + 8, 0x70C]. */
    /* and no glide runs: a glide started elsewhere (on coming back into GT Mode from the main menu
       it stays on, aimed at 0) would ease the arrow towards upright again in the frame below */
    R32(win + kGlide) = 0;
    {
        const float tz = -22.5f, dz = tz - RF(win + kCursorAngle);
        RF(win + kCursorAngle) = (dz < 1.0f && dz > -1.0f) ? tz : RF(win + kCursorAngle) + dz * 0.25f;
    }
    f_003A8888_t(c);
    if (frames)
        gt4_dbg("mouse: frame win %08X shown %u free %u glide %u angle %.2f target %.2f cursor %.1f,%.1f shown at %.1f,%.1f grab %08X under %08X",
                win, shown, freed, R32(win + kGlide), RF(win + kCursorAngle), RF(win + 0x1D2C), RF(win + kCursorX), RF(win + kCursorY), RF(win + 0x6EC), RF(win + 0x6F0),
                CALL(c, 0x003A7A98u, win, 0, 0, 0, 0, 0), CALL(c, 0x003A7C88u, win, 0, 0, 0, 0, 0));
    /* back as the page had them, unless the page set them meanwhile */
    if (R32(win + kShown) == 1)
        R32(win + kShown) = shown;
    if (R32(win + kFree) == 1)
        R32(win + kFree) = freed;
}

/* ---- 0x003A98D8 the cursor glides to the focus [0x00230CF8] (a0: the root window) ----
 * With the mouse in use the cursor stays where the mouse put it. */
void f_003A98D8_t(EeCtx *c);
void f_003A98D8(EeCtx *c)
{
    const uint32_t win = G32(4);
    f_003A98D8_t(c);
    if (gt4_mouse_mode())
        R32(win + kGlide) = 0;
}

/* ---- 0x001FDB58 the race menus' navigator [0x003EBF40] (a0: self, a1: the item, a2: the pad) ----
 * The button under the pointer takes the focus (each node's +0x90 is its centre in 640x480 menu space;
 * buttons are 30 apart, so +-14 rows). */
void f_001FDB58_t(EeCtx *c);
void f_001FDB58(EeCtx *c)
{
    const uint32_t item = G32(5);
    if (item) {
        float mx, my;
        uint32_t hit = 0;
        if (gt4_race_menu_mouse(&mx, &my)) {
            float best = 14.0f;
            for (uint32_t n = R32(item + 0x24); n; n = R32(n + 0x8C)) {
                const float dx = mx - RF(n + 0x90), dy = my - RF(n + 0x94);
                const float ady = dy < 0 ? -dy : dy;
                if ((dx < 0 ? -dx : dx) < 160.0f && ady < best) {
                    best = ady;
                    hit = n;
                }
            }
            if (hit)
                CALL(c, 0x003414E8u, item, hit, 0, 0, 0, 0); /* make it current [0x00475870] */
        }
        gt4_race_menu_over(hit != 0);
    }
    f_001FDB58_t(c);
}

/* ---- 0x0043ED10 a scroll window follows its focus [0x002D3610] (a0: self, a1/a2: out x/y) ----
 * Hovering focuses the widget under the pointer, and following that focus would scroll the content (the
 * GT Mode map) out from under it. With the mouse in use the content scrolls only while the pointer is
 * near the view's edges, like a PC map. The map sits in a nested root window whose own pointer never
 * moves, so the pointer comes from the mouse's window. View +0xEC [0xBC], content +0xF0 [0xC0]. */
static void SetContentScale(EeCtx *c, uint32_t content, float k)
{
    if (RF(content + 0x84) == k && RF(content + 0x88) == k) /* [0x6C/0x70] */
        return;
    /* mWidget::setScale(content, float[2]): the floats below the guest stack */
    const uint32_t v = (G32(29) - 0x400u) & ~15u;
    RF(v) = k;
    RF(v + 4) = k;
    CALL(c, 0x003D6EF0u, content, v, 0, 0, 0, 0);
}

void f_0043ED10_t(EeCtx *c);
void f_0043ED10(EeCtx *c)
{
    const uint32_t self = G32(4), outX = G32(5), outY = G32(6);
    const uint32_t view = R32(self + 0xEC), content = R32(self + 0xF0);
    if (!content || !CALL(c, 0x003D5328u, view, 0, 0, 0, 0, 0)) { /* the view is up [0x00266088] */
        f_0043ED10_t(c);
        return;
    }
    if (!gt4_mouse_mode()) {
        SetContentScale(c, content, 1.0f); /* keys again: the map back at its size */
        f_0043ED10_t(c);
        return;
    }
    const uint32_t root = CALL(c, 0x003D7BB8u, self, 0, 0, 0, 0, 0);
    if (!root) {
        f_0043ED10_t(c);
        return;
    }
    const uint32_t win = g_pointerWindow ? g_pointerWindow : root;
    float px = RF(win + kCursorX), py = RF(win + kCursorY);
    if (win != root) { /* the nested root's rect, in the pointer's window */
        px -= RF(root + kBounds);
        py -= RF(root + kBounds + 4);
    }
    float r[4], cr[4], cur[4];
    {
        const uint32_t s = (G32(29) - 0x400u) & ~15u;
        EeCtx save;
        /* global rect of the view [0x0025BAA0]: (w, &x, &y, &w, &h) */
        __builtin_memcpy(&save, c, sizeof save);
        GP(4) = SX(view), GP(5) = SX(s), GP(6) = SX(s + 4), GP(7) = SX(s + 8), GP(8) = SX(s + 12);
        GP(29) = SX((s - 0x100u) & ~15u), GP(31) = 0;
        gt4s_call(c, 0x003CDAC0u);
        __builtin_memcpy(c, &save, sizeof save);
        r[0] = RF(s), r[1] = RF(s + 4), r[2] = RF(s + 8), r[3] = RF(s + 12);
        /* local rect of the content [0x0025B500] */
        GP(4) = SX(content), GP(5) = SX(s), GP(6) = SX(s + 4), GP(7) = SX(s + 8), GP(8) = SX(s + 12);
        GP(29) = SX((s - 0x100u) & ~15u), GP(31) = 0;
        gt4s_call(c, 0x003CD558u);
        __builtin_memcpy(c, &save, sizeof save);
        cr[0] = RF(s), cr[1] = RF(s + 4), cr[2] = RF(s + 8), cr[3] = RF(s + 12);
        /* its position [0x0025B430] */
        GP(4) = SX(content), GP(5) = SX(s), GP(6) = SX(s + 4);
        GP(29) = SX((s - 0x100u) & ~15u), GP(31) = 0;
        gt4s_call(c, 0x003CD4B0u);
        __builtin_memcpy(c, &save, sizeof save);
        cur[0] = RF(s), cur[1] = RF(s + 4);
    }
    SetContentScale(c, content, 1.0f);
    const float rx = r[0], ry = r[1], rw = r[2], rh = r[3], cw = cr[2], ch = cr[3];
    if (px < rx) px = rx;
    if (px > rx + rw) px = rx + rw;
    if (py < ry) py = ry;
    if (py > ry + rh) py = ry + rh;
    const float edgeX = rw * 0.12f, edgeY = rh * 0.12f;
    float dx = 0, dy = 0;
    if (px < rx + edgeX)
        dx = px - (rx + edgeX);
    else if (px > rx + rw - edgeX)
        dx = px - (rx + rw - edgeX);
    if (py < ry + edgeY)
        dy = py - (ry + edgeY);
    else if (py > ry + rh - edgeY)
        dy = py - (ry + rh - edgeY);
    float tx = cur[0] - dx * 2.0f, ty = cur[1] - dy * 2.0f;
    if (tx < rw - cw) tx = rw - cw;
    if (tx > 0) tx = 0;
    if (ty < rh - ch) ty = rh - ch;
    if (ty > 0) ty = 0;
    RF(outX) = tx;
    RF(outY) = ty;
    GP(2) = 1;
}

/* ---- 0x003AA4F0 a widget's draw, after the pointer's hit test [0x002318C0] (a0: root, a1: widget) ----
 * Called last from 0x003AA138 [0x00231508] with the widget's rect pushed (depth +0x1CE8, rects at
 * +0x708 + depth * 0x38). A select box (the dealers' car strip, lists) only lets its current row into
 * the pointer's hit test (0x003D51B8), as its keys move the row. Its other rows count too, where the
 * pointer is inside them and every rect around them, so hovering picks them (the hover then moves the
 * box's row). A horizontal box holding the focus makes the wheel step it with left/right.
 * [ui_natives.c MouseSelectRow] */
extern void gt4_mouse_wheel_horizontal(int on);
void f_003AA4F0_t(EeCtx *c);
void f_003AA4F0(EeCtx *c)
{
    const uint32_t self = G32(4), w = G32(5);
    if (gt4_mouse_mode()) {
        const uint32_t parent = R32(w + kParent);
        if (KeyHandler(w) == kSelectBoxKeys) {
            const uint32_t root = CALL(c, 0x003D7BB8u, w, 0, 0, 0, 0, 0);
            const uint32_t f = root ? CALL(c, 0x003AED10u, root, 0, 0, 0, 0, 0) : 0;
            if (f && R32(f + kParent) == w)
                gt4_mouse_wheel_horizontal(R32(w + 0xD4) == 0); /* orientation [0xB0] */
        } else if (R32(self + kShown) && R32(self + kFree) && parent && KeyHandler(parent) == kSelectBoxKeys &&
                   !Hidden(w) && !Greyed(w) && !CALL(c, 0x003D51B8u, w, 0, 0, 0, 0, 0)) {
            const int depth = (int)R32(self + 0x1CE8);
            const float px = RF(self + kCursorX), py = RF(self + kCursorY);
            int inside = 1;
            for (int d = 1; d <= depth && inside; d++) {
                const uint32_t a = self + (uint32_t)d * 0x38 + 0x708;
                inside = RF(a) <= px && px < RF(a) + RF(a + 8) && RF(a + 4) <= py && py < RF(a + 4) + RF(a + 12);
            }
            if (inside)
                CALL(c, 0x003A7D08u, self, w, 0, 0, 0, 0); /* the widget under the pointer [0x0022F3A8] */
        }
    }
    f_003AA4F0_t(c);
}
