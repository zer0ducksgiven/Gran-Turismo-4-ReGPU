/* compiler: ee-gcc2.96-no-strict-aliasing */
/* The USB mouse's report for the UI (mUpdateContextPS2 reads it every frame into +0x348: ok, dx, dy,
 * wheel at +0x10, buttons at +0x14 (1 left, 2 right, 4 middle)), from the mouse's libdbc socket.
 *
 * Port: no USB mouse reaches the game, so the PC mouse stands in while the UI shows its pointer: its
 * buttons go here, and game_252A50 (src/game/runtime/input_natives.c) places the pointer itself, so
 * dx/dy stay 0. A click is then the UI's own mouse-button event on the widget under the pointer. */
typedef int s32;
struct R { s32 ok; char pad[0x14]; };
struct Obj { char pad[0x14]; s32 f14; };
extern "C" void *func_005A48D8(void *, int, unsigned int);
extern "C" int gt4_mouse_ui_buttons(); /* host: the buttons held, or -1 when the UI pointer is hidden */
extern "C" R func_005534E0(Obj *obj, int gt4_p1 = 0) {
    struct { R v; char pad[80]; } r__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    R &r = r__gt4buf.v;
    (void)obj;
    func_005A48D8(&r, 0, 0x18);
    const int buttons = gt4_mouse_ui_buttons();
    if (buttons >= 0) {
        r.ok = 1;
        *(s32 *)(r.pad + 0x10) = buttons; /* +0x14 */
    }
    return r;
}
