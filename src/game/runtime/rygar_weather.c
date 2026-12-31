/* Rygar Edition's weather in the game (include/rygar.h): which weather an event gets and when, its clock, and the tyres' grip
 * on wet, snowy and icy road. The numbers are in include/rygar_weather.h; the picture and the sound are the host's
 * (src/host/envlight.cpp, src/hal/rygar/weather.cpp), told through gt4_rygar_weather_shown.
 *
 * An event's weather is worked out from a few numbers (a Seed: GT4's own copy of a replay has them too). It is made as the
 * event, the round or the Arcade race is entered, and stays through Retry. The clock counts the game frames of the player's
 * race, so that a replay, whose frames are the same, has the same grip at every one of them. Adapted from the PS2 mod's
 * rygar_weather.c and rygar_grip.c by its author's permission.
 *
 * Since way 5 (include/rygar_climate.h) the ground is a state of its own that goes on with that clock, and a wheel's grip comes from the
 * water and the snow at its very place. The physics may work on several cars at once: they read it, and it changes between two frames only.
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
#define LINE 6 /* the racing line */
#define CARS 32
#define LINE_POINTS 2048

extern char *func_0034C190(void *conductor, int i);
/* GT Mode co-op (src/hal/coop_net.cpp): the event's weather, for those it is shared with; a shared race's */
extern void gt4_coop_weather_is(const RygarWeatherSeed *s);
extern int gt4_coop_weather(RygarWeatherSeed *to), gt4_coop_weather_ahead(RygarWeatherSeed *to);
extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern char *CourseData__getRunway(void *data);
extern const char *func_004472A0(void *spec); /* the course's name */
extern void func_0042EFF0(void *calendar, int *year, int *month, int *day); /* the career's date */
extern int func_003F4E40(void *contact);                 /* the surface a wheel is on, as the course has it */
extern char *func_00360F80(void *data, int wheel, int surface); /* its tyre there */
extern float func_00467470(void *car, int surface);
extern int func_0046BB48(void *course, unsigned line); /* the line there is for it, or -1 */
extern float func_004649F0(void *course, int line, int start, float *x, float *y, float *z, float distance);
extern float DynamicsConductor__GetCourseLength(void *conductor);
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
    RygarGround ground;           /* way >= 5 */
    struct { unsigned seed; int way; } ground_of; /* the race it is of */
    float x[RW_CELLS], z[RW_CELLS]; /* where its stretches are */
    float length;                 /* of the lap, metres */
    unsigned char stretch[CARS];  /* the one each car is on */
} w;

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static void look(unsigned ms) /* the plan at a moment, the ground, and the grip then */
{
    w.ms = ms;
    if (w.plan.way >= 5)
    {
        rygar_ground_go(&w.ground, &w.plan, ms, w.x, w.z);
        rygar_ground_shown(&w.ground, &w.plan.climate);
    }
    rygar_weather_at(&w.plan, ms);
    rygar_weather_grip(&w.plan, ms, &w.grip);
}
/* The race's plan is made: the ground at that moment. (The menus after a race show the one its cars have left) */
static void lay(unsigned ms)
{
    if (!ms || w.ground_of.seed != w.plan.seed || w.ground_of.way != w.plan.way || w.ground.steps * (unsigned)rygar_climate_step(&w.plan.climate) > ms)
        w.ground.begun = 0;
    w.ground_of.seed = w.plan.seed, w.ground_of.way = w.plan.way;
    look(ms);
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
        gt4_rygar_weather_shown(0, 0, 0, 0, 0);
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
        for (i = 0; i < RW_CELLS; i++) /* (no course yet: a lap of five kilometres) */
            w.x[i] = i * 20.0f, w.z[i] = 0;
        rygar_weather_make(&w.plan, &w.event);
        lay(0);
        gt4_rygar_weather_log(w.label, &w.event, &w.plan);
    }
    gt4_rygar_weather_picture();
}

/* The racing line, which the cars drive dry: the host lays it over the course's mesh */
static void the_line(void *conductor)
{
    static float points[LINE_POINTS][3];
    void *course = (char *)conductor + 0xDA50;
    int i, n;
    w.length = DynamicsConductor__GetCourseLength(conductor);
    n = w.length < 200 || func_0046BB48(course, LINE) != LINE ? 0 : (int)(w.length / 4);
    n = n > LINE_POINTS ? LINE_POINTS : n;
    for (i = 0; i < n; i++) /* (the game's course plane has y where the world has -z) */
    {
        float y;
        func_004649F0(course, LINE, 0, &points[i][0], &y, &points[i][1], i * (w.length / n));
        points[i][2] = -y;
    }
    gt4_rygar_weather_line(&points[0][0], n);
}

/* A scene is set up. mode: GT4's (0 the race, 1 B-Spec, 2 and 3 their replays, 4 a scene behind a menu). ours: a race that can
 * have weather. The menus show the weather of the start, and after the race that of the finish. */
void gt4_rygar_weather_scene(void *conductor, const char *label, int mode, int ours, int qualifying)
{
    static const RygarWeatherSeed none;
    int i;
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
    for (i = 0; i < CARS; i++)
        w.stretch[i] = 0;
    if (w.on)
    {
        rygar_weather_make(&w.plan, &w.race);
        if (P(conductor, 0xCBD8))
        {
            the_line(conductor);
            w.road = gt4_rygar_weather_road(func_004472A0(P(P(conductor, 0), 0x70)), CourseData__getRunway(P(P(conductor, 0xCBD8), 4)),
                w.plan.way >= 4 && w.plan.now.ground_mode == RW_SECTOR ? RW_PATCHES : w.plan.now.ground_mode, w.plan.now.ground_seed, &w.triangles);
            if (w.road)
                gt4_rygar_weather_stretches(w.x, w.z, RW_CELLS);
        }
        lay(w.racing ? 0 : w.end_ms);
    }
    gt4_rygar_weather_picture();
}

/* The clock of an endurance race by laps: so much a lap, gone through with the part of it that is driven. It never goes back, and
 * where the lap's number and the place in it don't change at once it doesn't jump */
static unsigned by_laps(const char *me)
{
    enum { MOST = 1000 }; /* a frame */
    const float part = w.length > 0 ? rw_unit(F(me, 0x4A4) / w.length) : 0;
    const unsigned now = (unsigned)(S16(me, 0x4AC) - 1) * w.race.lap_ms + (unsigned)(part * w.race.lap_ms);
    return now <= w.ms ? w.ms : now > w.ms + MOST ? w.ms + MOST : now;
}
/* The cars that have come to another stretch of the lap: they take some of its water along */
static void passing(void *conductor)
{
    const int cars = I(conductor, 0xF8A0) > CARS ? CARS : I(conductor, 0xF8A0);
    int i;
    if (w.plan.way < 5 || !(w.length > 0))
        return;
    for (i = 0; i < cars; i++)
    {
        const char *b = func_0034C190(conductor, i) + BODY;
        const int at = (int)(rw_wrap(F(b, 0x4A4) / w.length) * RW_CELLS) & (RW_CELLS - 1);
        if (at != w.stretch[i] && w.ground.passed[at] < 250)
            w.ground.passed[at]++;
        w.stretch[i] = (u8)at;
    }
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
        passing(conductor);
        look(!w.race.lap_ms ? (unsigned)((unsigned long long)w.frames * 50 / 3) : w.plan.way >= 5 ? by_laps(me) : (unsigned)(S16(me, 0x4AC) - 1) * w.race.lap_ms);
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

/* --- way 5: what lies at a place, and what this tyre makes of it --- */
static int nothing_lies(void) { return !(w.ground.most_wet > 0 || w.ground.most_snow > 0); }
static float tyre_on(void *car, int wheel, int on)
{
    const char *t = func_00360F80(P(car, 0x10), wheel, on);
    return F(t, 8 + on * 4) * func_00467470(car, on) * F(t, 0x16C);
}
/* A tyre's grip on another surface, beside its own on this one */
static float beside(void *car, int wheel, int on, int own)
{
    float a, b;
    if (on == own)
        return 1;
    a = tyre_on(car, wheel, on), b = tyre_on(car, wheel, own);
    a = b > 0 ? a / b : 1;
    return a < .3f ? .3f : a > 1.2f ? 1.2f : a;
}
static void spot_at(float along, float aside, float flat, float x, float z, RygarSpot *s)
{
    float cell[5];
    rygar_ground_cell(&w.ground, along, cell);
    rygar_climate_spot(cell, x, z, aside, flat, w.plan.seed, s);
}
static void hold_at(void *car, int wheel, int own, const RygarSpot *s, RygarHold *h)
{
    rygar_climate_hold(s, rygar_climate_degrees(&w.plan.climate, w.plan.now.minute), F(car, BODY + 0x53C), beside(car, wheel, rygar_weather_surface(own, RYGAR_WET), own),
        beside(car, wheel, rygar_weather_surface(own, RYGAR_SNOW), own), h);
}
/* Under a wheel. False: a dry road, or none of ours */
static int wheel_at(void *car, int i, RygarSpot *s)
{
    const char *c = (char *)car + 0x7B8 + i * 0x34;
    const int t = U16(c, 0xC);
    float along, aside, flat;
    if (!w.on || !w.road || nothing_lies() || P(car, 4) != w.conductor || U8(c, 0x30) || t >= w.triangles || !w.road[t].road || w.road[t].roofed & RYGAR_ROOF)
        return 0;
    gt4_rygar_weather_place(t, F(c, 0), F(c, 8), &along, &aside, &flat);
    spot_at(along, aside, flat, F(c, 0), F(c, 8), s);
    return s->film > 0 || s->pool > 0 || s->white > 0;
}
static int hold_of(void *car, int i, int own, RygarHold *h)
{
    RygarSpot s;
    if (!wheel_at(car, i, &s))
        return 0;
    hold_at(car, i, own, &s, h);
    return 1;
}
static int own_surface(void *car, int i) { return func_003F4E40((char *)car + 0x7B8 + i * 0x34); }

/* The surface a wheel runs on (func_00369888, each tick): on our wet and white road GT4's own ones. All that a wet or snowy course
 * has comes with them: the tyres' curves, their noise, the spray */
int gt4_rygar_weather_surface(void *car, int i, int surface)
{
    const RygarRoadTriangle *r;
    int ground;
    if (w.plan.way >= 5)
    {
        RygarHold h;
        return hold_of(car, i, surface, &h) ? rygar_weather_surface(surface, h.ground) : surface;
    }
    ground = w.on && w.plan.way >= 2 ? under(car, i, &r) : -1;
    return ground < RYGAR_WET ? surface : rygar_weather_surface(surface, ground);
}
/* The same for a piece of the road, not a wheel: the surface of a computer driver's line (own: the triangle's, kind: the line's own word
 * for it) and what its tyres keep of their grip there (ai_driver.c). along: 0..1 round the lap, x and z: the place; *left: of a dry road's
 * grip, less than 0 where only the kind of ground says it (the ways before) */
int gt4_rygar_weather_at(void *conductor, void *car, int triangle, int own, int kind, float along, float x, float z, float *grip, float *left)
{
    const RygarRoadTriangle *r;
    int ground;
    *grip = 1, *left = -1;
    if (w.on && w.road && conductor == w.conductor && w.plan.way >= 5)
    {
        RygarSpot s;
        RygarHold h;
        int on;
        *left = 1;
        if (nothing_lies() || triangle >= w.triangles || !w.road[triangle].road || w.road[triangle].roofed & RYGAR_ROOF)
            return kind;
        spot_at(along, 0, 1, x, z, &s);
        hold_at(car, 0, own, &s, &h);
        on = rygar_weather_surface(own, h.ground);
        *left = h.left, *grip = h.left / beside(car, 0, on, own);
        return on == own ? kind : on;
    }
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
    if (w.on && w.plan.way >= 5)
        return rygar_climate_noises(&w.plan);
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
        if (w.plan.way >= 5) /* (what the curves are of is the wheel's own word, +0x89: gt4_rygar_weather_surface has said it) */
        {
            const int own = own_surface(car, i);
            RygarHold h;
            if (!hold_of(car, i, own, &h))
                continue;
            k = h.left / beside(car, i, U8(car, 0x164 + i * 0xEC + 0x89), own);
        }
        else switch (under(car, i, &r))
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
        int ground;
        if (w.plan.way >= 5)
        {
            RygarSpot s;
            RygarHold h;
            if (wheel_at(car, i, &s))
                hold_at(car, i, own_surface(car, i), &s, &h), all += h.loose, white += s.white * h.loose;
            continue;
        }
        ground = under(car, i, &r);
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

void gt4_rygar_weather_picture(void) { gt4_rygar_weather_shown(w.on, w.racing, w.ms, w.on ? &w.plan : 0, w.on && w.plan.way >= 5 ? &w.ground : 0); }

/* A race's weather in its replay (rygar_race.c keeps it in the header) */
const RygarWeatherSeed *gt4_rygar_weather_kept(void) { return w.race.category != RW_NONE ? &w.race : 0; }
void gt4_rygar_weather_replay(const RygarWeatherSeed *s) { w.race = *s; }

/* How dirty a car on the track is: 0 washed, .8 as dirty as it gets (+0x6DC: its wear; func_003438C8 adds to it, but
 * for a car that GT4 keeps as new, as Arcade's are) */
float gt4_rygar_weather_dirt(int i)
{
    const char *car = w.on && w.conductor && i >= 0 && i < I(w.conductor, 0xF8A0) ? func_0034C190(w.conductor, i) : 0;
    return car ? F(car, 0x6DC + 0xC) : 0;
}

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
            RygarHold h;
            const int ground = w.plan.way < 5 ? under(me, i, &r) : hold_of(me, i, own_surface(me, i), &h) ? h.ground : -1;
            n += what == 16 ? ground == RYGAR_WET : ground >= RYGAR_SNOW;
        }
        return n;
    }
    case 17: return D_0088F2C0[2];
    case 19: return D_0088F2C0[3];
    /* way 5: the ground all round, in thousandths; the air in tenths of a degree */
    case 20: return (int)(w.ground.mean_wet * 1000);
    case 21: return (int)(w.ground.mean_pool * 1000);
    case 22: return (int)(w.ground.mean_snow * 1000);
    case 23: return (int)(rygar_climate_degrees(&w.plan.climate, w.plan.now.minute) * 10);
    case 24: return w.plan.climate.fronts;
    case 25: /* and under the player's wheels: the film, the puddle, the white, what is left of a dry road's grip; centimetres from the line */
    case 26:
    case 27:
    case 28:
    case 29:
    case 30: /* how far the mesh's way round the lap is from the game's own, thousandths of the lap */
    {
        char *me = w.on && w.racing && w.conductor ? func_0034C190(w.conductor, 0) : 0;
        float sum = 0;
        int i;
        for (i = 0; me && w.plan.way >= 5 && i < 4; i++)
        {
            const char *c = me + 0x7B8 + i * 0x34;
            RygarSpot s = { 0 };
            RygarHold h;
            float along = 0, aside = 0, flat = 0;
            h.left = 1;
            if (what < 29 && wheel_at(me, i, &s))
                hold_at(me, i, own_surface(me, i), &s, &h);
            if (what >= 29 && w.road && !U8(c, 0x30) && U16(c, 0xC) < w.triangles)
                gt4_rygar_weather_place(U16(c, 0xC), F(c, 0), F(c, 8), &along, &aside, &flat);
            along -= F(me, BODY + 0x4A4) / (w.length > 0 ? w.length : 1);
            along = rw_wrap(along + .5f) - .5f;
            sum += what == 25 ? s.film : what == 26 ? s.pool : what == 27 ? s.white : what == 28 ? h.left : what == 29 ? aside * .1f : along;
        }
        return (int)(sum * 250);
    }
    }
    return 0;
}
