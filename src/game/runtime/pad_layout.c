/* The controller's and the wheel's buttons, the same in the save and in gt4.ini (src/hal/pad_layout.cpp).
 *
 * The options (game +0x38CB0) have a block of controls at +0x11D0: a vtable, then player 1's and player 2's, 0xB8 bytes
 * each. In one of them the DualShock 2's set-up starts at +0x18 and the Driving Force Pro's at +0x8C, with the axes at
 * +0x11 of it and then a byte for each button, the function it has (func_0043B808, func_0043B9D8). */
typedef signed char s8;

extern char *g_pl_game __asm__("_D_00622F4C");
int gt4_layout_take(int device, s8 *block);        /* gt4.ini's into the block: 0 if it has none */
void gt4_layout_keep(int device, const s8 *block); /* the block into gt4.ini */
void gt4_layout_live(const s8 *pad);               /* what the race's keys go by */

static int touched; /* the player has changed something on the game's own page */

static s8 *block(char *controls, int device) { return (s8 *)controls + 4 + (device ? 0x8C : 0x18) + 0x11; }

/* GT4 has set these controls to its defaults: a new career, or the player's wish */
void gt4_layout_defaults(char *controls)
{
    int device;
    for (device = 0; device < 2; device++)
        gt4_layout_take(device, block(controls, device));
}

/* A save has loaded: it gets gt4.ini's, or gt4.ini its own */
void gt4_layout_loaded(char *game)
{
    char *controls = game + 0x38CB0 + 0x11D0;
    int device;
    touched = 0;
    for (device = 0; device < 2; device++)
        if (!gt4_layout_take(device, block(controls, device)))
            gt4_layout_keep(device, block(controls, device));
}

void gt4_layout_touched(void) { touched = 1; }

/* Each frame of the menus and of a race */
void gt4_layout_poll(void)
{
    static s8 seen[2][32];
    static int still;
    char *controls;
    int device, i, same = 1;
    if (!g_pl_game)
        return;
    controls = g_pl_game + 0x38CB0 + 0x11D0;
    gt4_layout_live(block(controls, 0));
    if (!touched)
        return;
    for (device = 0; device < 2; device++) {
        const s8 *now = block(controls, device);
        for (i = 0; i < (device ? 21 : 28); i++)
            if (seen[device][i] != now[i])
                seen[device][i] = now[i], same = 0;
    }
    if (!same)
        still = 0;
    else if (++still == 10) /* (not in the middle of a change: the page clears a button before it sets it) */
        for (device = 0; device < 2; device++)
            gt4_layout_keep(device, block(controls, device));
}
