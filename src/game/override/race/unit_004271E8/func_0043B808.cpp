/* port: with Z-tune's "Modern controller layout" (modern_pad) the DUALSHOCK 2's first layout is the modern one */
/* The controller set-up's own buttons: 16 functions at +0x1D, in the order Right, Left, Up, Down, Triangle, Circle, Cross,
 * Square, L1, R1, L2, R2, ... (ids: 2 shift down, 3 shift up, 4 accelerate, 5 brake; the names' table at 0x622E28).
 * +0x2E is padding in GT4: here 1 = the modern layout put in for GT4's own, 2 = GT4's own chosen by the player
 * (func_0043C170, func_0043C200). */
extern "C" int gt4_vspec_feature(const char *) throw();
extern "C" void func_0043B808(signed char *o, int a) {
    static const signed char first[16] = { 0, 1, 16, -1, 7, 6, 4, 5, 10, 8, 2, 3, -1, 15, 17, 9 };
    o[0x10] = a ? a : 1;
    o[0x11] = 0;
    for (int i = 0x12; i <= 0x1A; i++) o[i] = -1;
    o[0x1B] = 3;
    o[0x1C] = 4;
    for (int i = 0; i < 16; i++) o[0x1D + i] = first[i];
    o[0x2E] = 0;
    if (gt4_vspec_feature("modern_pad")) {
        o[0x23] = 3; /* Cross: shift up */
        o[0x24] = 2; /* Square: shift down */
        o[0x27] = 5; /* L2: brake */
        o[0x28] = 4; /* R2: accelerate */
        o[0x2E] = 1;
    }
}
