/* Rygar Edition's weather in the game (include/rygar.h): which weather an event gets and when, its clock, and the tyres' grip
 * on wet, snowy and icy road. The numbers are in include/rygar_weather.h; the picture and the sound are the host's
 * (src/host/envlight.cpp, src/hal/rygar/weather.cpp), told through gt4_rygar_weather_shown.
 *
 * An event's weather is worked out from a few numbers (a Seed: GT4's own copy of a replay has them too). It is made as the
 * event, the round or the Arcade race is entered, and stays through Retry. The clock counts the game frames of the player's
 * race, so that a replay, whose frames are the same, has the same grip at every one of them. Adapted from the PS2 mod's
 * rygar_weather.c and rygar_grip.c by its author's permission.
 */
#include "../include/rygar.h"
#include "../include/rygar_weather.h"

typedef unsigned char u8;
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define U16(p, o) (*(unsigned short *)((char *)(p) + (o)))
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define BODY 0x104
#define PART (1.0f / 65536)

extern char *func_0034C190(void *conductor, int i);
/* GT Mode co-op (src/hal/coop_net.cpp): the event's weather, for those it is shared with; a shared race's */
extern void gt4_coop_weather_is(const RygarWeatherSeed *s);
extern int gt4_coop_weather(RygarWeatherSeed *to), gt4_coop_weather_ahead(RygarWeatherSeed *to);
extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern char *CourseData__getRunway(void *data);
extern const char *func_004472A0(void *spec); /* the course's name */
extern void func_0042EFF0(void *calendar, int *year, int *month, int *day); /* the career's date */
extern char *D_00622F4C;
extern char D_0088F2C0[]; /* the tyre noises loaded (func_003922B0) */

static struct
{
    char label[64];
    RygarWeatherSeed event, race; /* the event's, and of the race on the track (a replay's its own) */
    RygarWeatherPlan plan;        /* the race's */
    RygarGrip grip;
    int on;                       /* there is weather to show: from the event's menu until it is left */
    int racing;                   /* a race or its replay runs (else a menu before or after it) */
    unsigned frames, ms, end_ms;  /* the clock, and where the last race left it: the menus after it look like the finish */
    char *conductor;
    int qualifying, replaying;
    const RygarRoadTriangle *road;
    int triangles;
} w;

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static void plan_of(const RygarWeatherSeed *s)
{
    static const char *const sunday[] = { "", "am_sunday_0001", "am_sunday_0002", "am_sunday_0003" };
    rygar_weather_plan(&w.plan, sunday[s->sunday & 3], s->category, s->seed, s->year, s->month, s->day, s->duration_ms, s->odds * .1f);
    w.plan.way = s->way;
    if (s->way >= 3 && !(s->sunday & 3))
        rygar_weather_clear(&w.plan);
    rygar_weather_choose(&w.plan, s->time, s->sky);
}
static void look(unsigned ms) /* the plan at a moment, and the grip then */
{
    w.ms = ms;
    rygar_weather_at(&w.plan, ms);
    rygar_weather_grip(&w.plan, ms, &w.grip);
}

/* The event's weather, once: the same event again (Retry, back from the garage) keeps it. label 0: it is left */
void gt4_rygar_weather_event(const char *label)
{
    static const RygarWeatherSeed none;
    int i, year = 2005, month = 5, day = 1;
    if (!label)
    {
        w.label[0] = 0;
        w.on = w.racing = 0;
        w.event = none;
        gt4_coop_weather_is(&w.event);
        gt4_rygar_weather_shown(0, 0, 0, 0);
        return;
    }
    if (same(label, w.label))
        return;
    for (i = 0; label[i] && i < 63; i++)
        w.label[i] = label[i];
    w.label[i] = 0;
    if (D_00622F4C)
        func_0042EFF0(D_00622F4C + 0x568, &year, &month, &day);
    w.event = none;
    if (!gt4_coop_weather_ahead(&w.event))
        gt4_rygar_weather_seed(label, year, month, day, &w.event);
    gt4_coop_weather_is(&w.event);
    w.on = w.event.category != RW_NONE;
    w.racing = 0;
    w.end_ms = 0;
    w.race = w.event;
    if (w.on)
    {
        plan_of(&w.event);
        look(0);
        gt4_rygar_weather_log(w.label, &w.event, &w.plan);
    }
    gt4_rygar_weather_picture();
}

/* A scene is set up. mode: GT4's (0 the race, 1 B-Spec, 2 and 3 their replays, 4 a scene behind a menu). ours: a race that can
 * have weather. The menus show the weather of the start, and after the race that of the finish. */
void gt4_rygar_weather_scene(void *conductor, const char *label, int mode, int ours, int qualifying)
{
    static const RygarWeatherSeed none;
    w.conductor = conductor;
    w.qualifying = qualifying;
    w.replaying = mode == 2 || mode == 3;
    w.racing = mode < 4;
    w.frames = 0;
    w.road = 0;
    w.triangles = 0;
    if (!w.replaying) /* (a replay from a card has brought its own: gt4_rygar_weather_replay) */
    {
        if (w.racing && ours && label)
            gt4_rygar_weather_event(label); /* (Arcade's races have no event before them) */
        if (w.racing && ours && label)
            gt4_coop_weather(&w.event); /* (one shared with friends: the same for all) */
        w.race = ours && label && same(label, w.label) ? w.event : none;
        w.racing = mode < 4;
    }
    w.on = w.race.category != RW_NONE;
    gt4_rygar_lamps_course(func_004472A0(P(P(conductor, 0), 0x70)));
    if (w.on)
    {
        plan_of(&w.race);
        look(w.racing ? 0 : w.end_ms);
        if (P(conductor, 0xCBD8))
            w.road = gt4_rygar_weather_road(func_004472A0(P(P(conductor, 0), 0x70)), CourseData__getRunway(P(P(conductor, 0xCBD8), 4)),
                w.plan.way >= 4 && w.plan.now.ground_mode == RW_SECTOR ? RW_PATCHES : w.plan.now.ground_mode, w.plan.now.ground_seed, &w.triangles);
    }
    gt4_rygar_weather_picture();
}

void gt4_rygar_weather_frame(void *conductor) /* once a game frame of the race, after its physics */
{
    char *me;
    if (!w.on || !w.racing || conductor != w.conductor)
        return;
    me = func_0034C190(conductor, 0) + BODY;
    if (!w.qualifying && S16(me, 0x4AC) >= 1 && !U8(me, 0x4B2)) /* from the line to the line */
    {
        w.frames++;
        look(w.race.lap_ms ? (unsigned)(S16(me, 0x4AC) - 1) * w.race.lap_ms : (unsigned)((unsigned long long)w.frames * 50 / 3));
        if (!w.replaying)
            w.end_ms = w.ms;
    }
    gt4_rygar_weather_picture();
}

/* What lies on the road under a wheel: RYGAR_DRY, _WET, _SNOW, _ICE; -1 where it is no road of ours */
static int under(void *car, int i, const RygarRoadTriangle **at)
{
    const char *c = (char *)car + 0x7B8 + i * 0x34;
    const int t = U16(c, 0xC);
    if (!w.on || !w.road || P(car, 4) != w.conductor || U8(c, 0x30) || t >= w.triangles || !w.road[t].road)
        return -1;
    *at = w.road + t;
    return rygar_weather_ground(&w.plan, &w.grip, (*at)->along * PART, (*at)->weight * PART, (*at)->white * PART, (*at)->roofed);
}

/* The surface a wheel runs on (func_00369888, each tick): on our wet and white road GT4's own ones. All that a wet or snowy course
 * has comes with them: the tyres' curves, their noise, the spray */
int gt4_rygar_weather_surface(void *car, int i, int surface)
{
    const RygarRoadTriangle *r;
    const int ground = w.on && w.plan.way >= 2 ? under(car, i, &r) : -1;
    return ground < RYGAR_WET ? surface : rygar_weather_surface(surface, ground);
}
/* The same for a piece of the road, not a wheel: the surface of a computer driver's line (own: the triangle's, kind: the line's own word
 * for it) and what its tyres keep of their grip there (ai_driver.c) */
int gt4_rygar_weather_at(void *conductor, int triangle, int own, int kind, float *grip)
{
    const RygarRoadTriangle *r;
    int ground;
    *grip = 1;
    if (!w.on || !w.road || conductor != w.conductor || triangle >= w.triangles || !w.road[triangle].road)
        return kind;
    r = w.road + triangle;
    ground = rygar_weather_ground(&w.plan, &w.grip, r->along * PART, r->weight * PART, r->white * PART, r->roofed);
    switch (ground)
    {
    case RYGAR_WET: *grip = w.grip.wet + (w.grip.wet_heavy - w.grip.wet) * rygar_weather_heavy(&w.plan, r->along * PART); break;
    case RYGAR_SNOW: *grip = w.grip.snow; break;
    case RYGAR_ICE: *grip = w.grip.ice; break;
    default: return kind;
    }
    return w.plan.way >= 2 ? rygar_weather_surface(own, ground) : kind;
}
/* What the tyres throw up: a course's scene has a row for each kind of ground (17 words at 0x4D0: colour, opacity, size and growth,
 * speed, spin, how fast it fades, fall, size at its end, how many). Where GT4 has neither water nor snow those rows are blank
 * (black, opaque: dark blots on the cars) or a rally's brown dust: a race that can have either gets a copy of the scene with rows of
 * ours, and draws them as Tsukuba Wet does its spray: into a layer of half the size, behind what stands before it */
char *gt4_rygar_weather_smoke(char *scene)
{
    enum { ROWS = 0x4D0, ROW = 0x44, SNOW = 4, WATER = 5, SIZE = 0x920 };
    static const float water[13] = { 1, 1, 1, .09f, 1, 3.2f, 1.25f, 240, .04f, 0, 0, .5f, 1 }, snow[13] = { 1.2f, 1.23f, 1.28f, .08f, .7f, 3, .5f, 30, .1f, 0, 0, .5f, .5f };
    static union { unsigned long long align; char bytes[SIZE]; } ours;
    char *row;
    int i;
    if (!scene || scene == ours.bytes || !gt4_rygar_weather_noises())
        return scene;
    for (i = 0; i < SIZE; i++)
        ours.bytes[i] = scene[i];
    I(ours.bytes, 0x914) = I(ours.bytes, 0x91C) = 2;
    row = ours.bytes + ROWS + WATER * ROW;
    if (F(row, 0) + F(row, 4) + F(row, 8) < .3f)
    {
        for (i = 0; i < 13; i++)
            F(row, i * 4) = water[i];
        I(row, 0x40) = 6;
    }
    row = ours.bytes + ROWS + SNOW * ROW;
    if (F(row, 8) < .8f)
    {
        for (i = 0; i < 13; i++)
            F(row, i * 4) = snow[i];
        I(row, 0x40) = 40;
    }
    return ours.bytes;
}
int gt4_rygar_weather_noises(void) /* their banks, loaded with the race's when the weather can bring them (func_00360348's bits) */
{
    int i, bits = 0;
    for (i = 0; w.on && i < w.plan.count; i++)
        bits |= (w.plan.rows[i].wet > 0 || w.plan.rows[i].rain > 0 ? 4 : 0) | (w.plan.rows[i].cover > 0 ? 8 : 0);
    return bits;
}

/* The tyres of a car, right after their curves (func_00351850): along (+0x54) and across (+0x58) */
void gt4_rygar_weather_tyres(void *car, int wheels)
{
    int i;
    if (!w.on || !w.road || P(car, 4) != w.conductor)
        return;
    for (i = 0; i < wheels && i < 4; i++)
    {
        const RygarRoadTriangle *r;
        float k = 1;
        switch (under(car, i, &r))
        {
        case RYGAR_WET: k = w.grip.wet + (w.grip.wet_heavy - w.grip.wet) * rygar_weather_heavy(&w.plan, r->along * PART); break;
        case RYGAR_SNOW: k = w.grip.snow; break;
        case RYGAR_ICE: k = w.grip.ice; break;
        default: continue;
        }
        F(car, 0x164 + i * 0xEC + 0x54) *= k;
        F(car, 0x164 + i * 0xEC + 0x58) *= k;
    }
}

/* How loose the road is under a car's wheels, for the player's hands (pad_feel.c): 0 dry, about a third in light rain, two thirds
 * in heavy, most of it on snow, 1 on ice; *snow: how much of that is white */
float gt4_rygar_weather_loose(void *car, int wheels, float *snow)
{
    float all = 0, white = 0;
    int i;
    *snow = 0;
    if (!w.on || !w.road || P(car, 4) != w.conductor || wheels < 1)
        return 0;
    for (i = 0; i < wheels && i < 4; i++)
    {
        const RygarRoadTriangle *r;
        const int ground = under(car, i, &r);
        if (ground == RYGAR_WET)
            all += .35f + .35f * rw_unit(w.plan.now.rain + (w.plan.heavy_rain - w.plan.now.rain) * rygar_weather_heavy(&w.plan, r->along * PART));
        else if (ground >= RYGAR_SNOW)
        {
            const float much = ground == RYGAR_ICE ? 1 : .8f;
            all += much, white += much;
        }
    }
    *snow = white / i;
    return all / i;
}

int gt4_rygar_weather_lamps(void) { return w.on ? w.plan.lamps : -1; } /* the cars': on, off, -1 as GT4 has them */
static float plan_sun(void)
{
    return w.plan.way >= 4 ? rygar_weather_sun_at(&w.plan.now, 370.0f, 1100.0f) : rygar_weather_sun(&w.plan.now);
}
/* its disc, its rays and the cars' shadows: 1 as GT4 has them, 0 none */
float gt4_rygar_weather_sun(void) { return w.on ? plan_sun() * gt4_rygar_env_sunlight() : 1; }
int gt4_rygar_weather_sunless(void) { return w.on && plan_sun() < .4f; } /* too weak for shadows, but for a while */

void gt4_rygar_weather_picture(void) { gt4_rygar_weather_shown(w.on, w.racing, w.ms, w.on ? &w.plan : 0); }

/* A race's weather in its replay (rygar_race.c keeps it in the header) */
const RygarWeatherSeed *gt4_rygar_weather_kept(void) { return w.race.category != RW_NONE ? &w.race : 0; }
void gt4_rygar_weather_replay(const RygarWeatherSeed *s) { w.race = *s; }

int gt4_rygar_weather_state(int what) /* (the automation's) */
{
    switch (what)
    {
    case 0: return w.on;
    case 1: return w.race.category;
    case 2: return (int)w.race.seed;
    case 3: return (int)w.ms;
    case 4: return (int)w.plan.now.minute % 1440;
    case 5: return (int)(w.plan.now.rain * 1000);
    case 6: return (int)(w.plan.now.wet * 1000);
    case 7: return (int)(w.plan.now.snow * 1000);
    case 8: return (int)(w.plan.now.cover * 1000);
    case 9: return (int)(w.plan.now.fog * 1000);
    case 10: return (int)(w.plan.now.clouds * 1000);
    case 11: return (int)(w.grip.wet * 10000);
    case 12: return (int)(w.grip.snow * 10000);
    case 13: return w.triangles;
    case 14: return w.plan.lamps;
    case 15: return w.plan.now.ground_mode;
    case 16: /* the player's wheels on a wet road and on a white one, and whether their noises are loaded */
    case 18:
    {
        char *me = w.on && w.racing && w.conductor ? func_0034C190(w.conductor, 0) : 0;
        int i, n = 0;
        for (i = 0; me && i < 4; i++)
        {
            const RygarRoadTriangle *r;
            const int ground = under(me, i, &r);
            n += what == 16 ? ground == RYGAR_WET : ground >= RYGAR_SNOW;
        }
        return n;
    }
    case 17: return D_0088F2C0[2];
    case 19: return D_0088F2C0[3];
    }
    return 0;
}
