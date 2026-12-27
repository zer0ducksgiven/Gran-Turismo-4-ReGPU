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
 * camera and beside the picture are left out here, by a box well larger than the car around its place (the matrix is the
 * world's still: the figure's own bones bring the car's). GT4_CREW_ALL=1 (tests): all of them, as before */
extern int gt4_box_hidden(const float *lo, const float *hi); /* model_render.c */
extern float func_00344798(void *car, float t), func_003447F8(void *car, float t), func_00344828(void *car, float t); /* its x, y, z */
static float g_crewTime; /* the time the car being drawn is drawn at (slot 29's) */
int gt4_crew_hidden(char *model)
{
    float lo[3], hi[3];
    static int all = -1;
    void *car = *(void **)(model + 4);
    int i;
    if (all < 0)
        all = gt4_envflag("GT4_CREW_ALL");
    if (all || !car)
        return 0;
    lo[0] = func_00344798(car, g_crewTime), lo[1] = func_003447F8(car, g_crewTime), lo[2] = func_00344828(car, g_crewTime);
    for (i = 0; i < 3; i++)
        hi[i] = lo[i] + 3.5f, lo[i] -= 3.5f;
    return gt4_box_hidden(lo, hi);
}

/* A figure's posture (RaceCarModel slot 29: an arm's and a leg's joints solved, the dearest of all it takes) was worked out for each
 * car of each picture, seen or not. It is noted now, and worked out as the figure is drawn (slot 30). GT4 does it once a picture,
 * for the first view that asks (the crew model's +0x7C0, which slot 28 clears), so the first asking is kept and the last one:
 * a later one only sets the view's own marks. No history is kept in it. GT4_CREW_ALL=1 (tests): at once, as before */
struct CrewNote { char *model; int asked, first[2], last[2]; float firstTime, lastTime; unsigned age; };
static struct CrewNote g_crewNotes[128];
static unsigned g_crewAge;
extern void gt4_crew_posture(char *model, int p, int q, float t); /* RaceCarModel__virtual_29.cpp */
static struct CrewNote *crew_note(char *model, int make)
{
    struct CrewNote *room = 0;
    int i;
    for (i = 0; i < 128; i++)
    {
        struct CrewNote *n = &g_crewNotes[i];
        if (n->asked && n->model == model)
            return n;
        if (!room && (!n->asked || g_crewAge - n->age > 4096u)) /* (an old one's car is gone) */
            room = n;
    }
    if (!make || !room)
        return 0;
    room->model = model, room->asked = 0;
    return room;
}
int gt4_crew_later(char *model, int p, int q, float t) /* 0: it is to be worked out now */
{
    static int all = -1;
    struct CrewNote *n;
    g_crewTime = t;
    if (all < 0)
        all = gt4_envflag("GT4_CREW_ALL");
    if (all || *(int *)(model + 0x5E0 + 0x7C0) > 0 || !(n = crew_note(model, 1)))
        return 0;
    if (!n->asked)
        n->first[0] = p, n->first[1] = q, n->firstTime = t;
    n->last[0] = p, n->last[1] = q, n->lastTime = t;
    n->asked++, n->age = ++g_crewAge;
    return 1;
}
void gt4_crew_drop(char *model) /* a new picture */
{
    struct CrewNote *n = crew_note(model, 0);
    if (n)
        n->asked = 0;
}
/* A driver small in the picture (a metre under 3.5% of its height: some 30 metres off) has its joints solved 20 times a second, and is only
 * put where its car is in the pictures between: GT4's own way for a picture's second view, with the count of the solved (+0x7C0) set */
extern float gt4_metre_seen(const float *at); /* model_render.c */
extern unsigned gt4_damage_vsync_host(void); /* the VBLANKs since the start */
static int crew_solved_lately(char *model)
{
    static struct { char *model; void *car; unsigned at; } solved[64];
    static int next;
    void *car = *(void **)(model + 4);
    const unsigned now = gt4_damage_vsync_host();
    float at[3];
    int i;
    for (i = 0; i < 64 && !(solved[i].model == model && solved[i].car == car); i++)
        ;
    if (i < 64 && now - solved[i].at < 3u)
    {
        at[0] = func_00344798(car, g_crewTime), at[1] = func_003447F8(car, g_crewTime), at[2] = func_00344828(car, g_crewTime);
        if (gt4_metre_seen(at) < 0.07f)
            return 1;
    }
    if (i == 64)
        i = next++ & 63, solved[i].model = model, solved[i].car = car;
    solved[i].at = now;
    return 0;
}
void gt4_crew_now(char *model) /* its figures are about to be drawn */
{
    struct CrewNote *n = crew_note(model, 0), k;
    int *const done = (int *)(model + 0x5E0 + 0x7C0), *const done2 = (int *)(model + 0xE20 + 0x7C0);
    if (!n)
        return;
    k = *n, n->asked = 0;
    if (crew_solved_lately(model))
    {
        const int two = *(int *)(model + 0x1674), was = *done2;
        *done = 1;
        if (two)
            *done2 = 1;
        gt4_crew_posture(model, k.last[0], k.last[1], k.lastTime);
        *done = 0;
        if (two)
            *done2 = was;
        return;
    }
    gt4_crew_posture(model, k.first[0], k.first[1], k.firstTime);
    if (k.asked > 1)
        gt4_crew_posture(model, k.last[0], k.last[1], k.lastTime);
}

/* The mirror shows all of the course that the view ahead has, not GT4's short list for it (RacePS2Base::render_back_mirror) */
int gt4_mirror_whole(void)
{
    return gt4_car_detail_host() != 0;
}
