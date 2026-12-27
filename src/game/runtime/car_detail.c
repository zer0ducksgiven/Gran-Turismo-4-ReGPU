/* Car detail (gt4.ini car_detail): how far away race cars keep their detailed models.
 *
 * A car body has three models. Its callback picks one from the car's size on screen against a limit: the first above
 * the limit, the second above 0.33 of it, else the third. RacePS2Base::render_cars (0x00340950) sets the limit before
 * each car: the course's (220 on most), half of it for the player's car or the one a replay follows. On a PS2 a rival
 * drops to the second model about 8 m from the chase view, and to the third about 23 m. Lowering the limit moves both
 * out. The wheels have their own sizes (func_003B1750), scaled the same way.
 * The first of them is the showroom's body, triangle for triangle (car/menu/ has finer wheels and tyres).
 * The mirror and the wet road's reflections ask for the third model by number, so they keep it. */
extern int gt4_envflag(const char *name);
extern int gt4_car_detail_host(void); /* src/hal/game.cpp: 0 original, 1 high, 2 ultra, 3 max */

/* How many times GT4's distances. Ultra stops at ten: a rival there is about 75 m away and about a dozen PS2 pixels wide,
 * and drawing a full grid's first models at any distance costs a third of the frame rate. */
static float Reach(void)
{
    const int d = gt4_car_detail_host();
    return d == 0 ? 1.0f : d == 1 ? 3.0f : d == 2 ? 10.0f : 1.0e6f; /* (max: the first model however far) */
}

float gt4_car_lod_limit(float limit)
{
    return limit / Reach();
}

float gt4_wheel_lod_size(float size)
{
    return size * Reach();
}

/* Open cars' drivers: on a PS2 two cars at most had one, now any field's cars may (gt4.ini roofs_down), and a figure takes as long to
 * pose and draw as a car. GT4 looks whether a car's body is in the picture, but never whether its driver is: those behind the
 * camera and beside the picture are left out here (by a box well larger than the figure, in the matrix the car is drawn
 * with). GT4_CREW_ALL=1 (tests): all of them, as before */
extern int gt4_box_hidden(const float *lo, const float *hi); /* model_render.c */
int gt4_crew_hidden(void)
{
    static const float lo[3] = { -2.0f, -1.5f, -3.0f }, hi[3] = { 2.0f, 3.0f, 3.0f };
    static int all = -1;
    if (all < 0)
        all = gt4_envflag("GT4_CREW_ALL");
    return !all && gt4_box_hidden(lo, hi);
}

/* The mirror shows all of the course that the view ahead has, not GT4's short list for it (RacePS2Base::render_back_mirror) */
int gt4_mirror_whole(void)
{
    return gt4_car_detail_host() != 0;
}
