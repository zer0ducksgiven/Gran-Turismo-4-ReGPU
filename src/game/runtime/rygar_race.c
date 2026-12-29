/* Rygar Edition in the race (include/rygar.h): penalties with their reason, track limits, disqualification, the cups' starts.
 *
 * GT4 has the penalty itself: a car's seconds (AutomobileSetCrashPenalty), counted down in game frames while its engine is
 * held back, the message, and the limits a contact must pass (the conductor's +0xF860 a car, +0xF861 a wall, +0xF862 the
 * seconds). Everything here counts game frames, whatever the physics rate is, and only for the player's own driving: not
 * under B-Spec, on autopilot or past the line. In a replay the race's rules come from its header and the same things happen
 * at the same frames, as its physics do.
 */
#include "../include/ai_race.h"
#include "../include/race_options.h"
#include "../include/rygar.h"
#include "../include/rygar_rules.h"
#include "../include/rygar_tyres.h"

typedef unsigned char u8;
typedef unsigned short u16;
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define S8(p, o) (*(signed char *)((char *)(p) + (o)))
#define U16(p, o) (*(u16 *)((char *)(p) + (o)))
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define BODY 0x104 /* the car's own block in an entrant */

extern char *func_0034C190(void *conductor, int i);
extern int func_0034C210(void *conductor); /* counting down */
extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern int SPEC_DATABASE__DatabaseStorage__getRow_2(void *db, int key, int table, void *row);
extern char D_006235A8[];
extern u8 DynamicsConductor__getCourseType(void *conductor);
extern void AutomobileSetCrashPenalty(void *body, int seconds);
extern u16 AutomobileGetCrashPenalty(void *body);
extern int func_003F4EA0(void *contact); /* the surface under a wheel is off the paved road */
extern char *CourseData__getRunway(void *data);
extern void func_00343D78(char *entrant, int mode); /* finishes a car */
extern void func_0035DF80(void *race, int event, int player, int b);
extern int func_0057DA20(char *to, const char *format, ...);
extern char DynamicsConductorSinglePlayer__vtable[];
extern char DynamicsConductorFreePractice__vtable[];
extern void gt4_dbg(const char *, ...);

enum { NONE, CONTACT, WALL, CONE, LIMITS, IMPACT };
static const char *const kReason[] = { "", "reason.contact", "reason.wall", "reason.cone", "reason.limits", "" };
#define DQ_FRAMES 180 /* the message's three seconds before the race ends */

static struct
{
    char *conductor;
    Gt4RygarRules rules;
    int qualifying, replay;
    const u8 *road;
    int triangles;
    RygarWheelRule wheels;
    RygarImpact impact;
    RygarKnocked knocked;
    int again;  /* the object hit now had been hit before */
    int reason;
    int out, end; /* the car disqualified (its place in the entry list + 1), the frames until its race ends */
    float force;
    float peak;  /* the hardest impact so far */
    int count;   /* penalties given */
    char *message;
    char under[64];
} g;
static RygarWeatherSeed g_none;
static Gt4RygarRules g_replay; /* the rules the replay last loaded was driven with */
static int g_replay_cones;     /* and whether a cone cost time only once in it: in an older one, every time it was hit */

static int g_test_reason; /* (read by the automation: the last reason, kept) */
int gt4_rygar_state(int what)
{
    switch (what)
    {
    case 0: return g.reason;
    case 1: return g.count;
    case 2: return g.out;
    case 3: return (int)(g.peak * 100.0f);
    case 4: return g_test_reason;
    case 5: return g.rules.penalties;
    case 6: return g.rules.dq;
    case 7: return g.road ? g.triangles : 0;
    }
    return 0;
}

static int replaying(char *conductor)
{
    char *base = P(P(conductor, 0), 0x84);
    return base && (unsigned)I(base, 0xCC8) >= 2;
}
static int ours(char *conductor) /* the single player's races, and their qualifying */
{
    return P(conductor, 0x10140) == DynamicsConductorSinglePlayer__vtable || P(conductor, 0x10140) == DynamicsConductorFreePractice__vtable;
}

/* A course for one or two, laid out as a circuit or a stage: the rally stages, the snow and Fuji's slalom keep GT4's own rules
 * (the drag strips, for two as well, have a layout of their own) */
static int for_two(char *race)
{
    unsigned char row[32] __attribute__((aligned(8)));
    return SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, I(P(race, 0x70), 0xA0), 0x22, row) && row[17] <= 2 && row[18] == 0;
}

static int loose(void *conductor) /* dirt or snow */
{
    const int type = DynamicsConductor__getCourseType(conductor);
    return type == 2 || type == 3;
}
static void rules(char *conductor, Gt4RygarRules *to)
{
    static const Gt4RygarRules none;
    char *race = P(conductor, 0);
    *to = none;
    if (!ours(conductor) || !race || !P(race, 0x70))
        return;
    if (replaying(conductor))
        *to = g_replay;
    else
        gt4_rygar_rules(SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)), to);
    if (loose(conductor) || for_two(race))
        to->penalties = to->dq = 0;
}

int gt4_rygar_fresh(void *conductor)
{
    Gt4RygarRules r;
    rules(conductor, &r);
    return r.fresh;
}
int gt4_rygar_start(void *conductor) /* the cup's */
{
    Gt4RygarRules r;
    if (P(conductor, 0x10140) != DynamicsConductorSinglePlayer__vtable || replaying(conductor))
        return 0; /* (a replay has its own: gt4port_start_used) */
    rules(conductor, &r);
    return r.start;
}

extern long long func_00443E00(void *db, int name, int table); /* a row's id, -1: none */
extern const char *func_00447F08(long long course);            /* its start code: 0 first, it stands */
extern const char *func_00443E60(void *db, long long id);      /* a row's name */
/* What gt4_choose_start (DynamicsConductor__initialize.cpp) will answer, from the rows it works with */
int gt4_rygar_start_of(const char *label)
{
    unsigned char row[256] __attribute__((aligned(8))), course[32] __attribute__((aligned(8)));
    const long long id = func_00443E00(D_006235A8, (int)label, 35);
    Gt4RygarRules r;
    const char *code;
    int i, own = 0, free, rolls;
    if (id == -1 || !SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, (int)id, 35, row) || !SPEC_DATABASE__DatabaseStorage__getRow_2(D_006235A8, I(row, 0), 0x22, course))
        return 0;
    for (i = 0; i < 6; i++) /* a car with a place, a speed or a wait of its own */
        own |= row[0x8C + i] | (i ? U16(row, 0x2C + i * 2) | row[0x7F + i] : (u16)I(row, 0x14) | row[0x42]);
    code = func_00447F08(0x2200000000LL | (unsigned)I(row, 0));
    free = !own && gt4_start_free(row[0x40], row[0x3E], course[18]);
    rolls = !own && code[0] && code[0] != '0';
    gt4_rygar_rules(label, &r);
    i = gt4_start_type();
    if (i == GT4_START_GAME)
        i = r.start;
    return gt4_start_rolls(i, rolls, gt4_course_never_rolls(func_00443E60(D_006235A8, 0x2200000000LL | (unsigned)I(row, 0))), free) ? GT4_START_ROLLING : GT4_START_STANDING;
}

extern void func_00360348(void *conductor);
static void weather(char *conductor)
{
    char *race = P(conductor, 0), *base = race ? P(race, 0x84) : 0;
    gt4_rygar_weather_scene(conductor, race && P(race, 0x70) ? SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)) : 0, base ? I(base, 0xCC8) : 0,
        ours(conductor) && !loose(conductor), g.qualifying);
}

void gt4_rygar_race_begin(void *conductor)
{
    static const RygarWheelRule wheels;
    static const RygarImpact impact;
    g.conductor = conductor;
    g.wheels = wheels;
    g.impact = impact;
    g.reason = g.out = g.end = g.count = g_test_reason = 0;
    g.force = g.peak = 0.0f;
    g.knocked.count = g.again = 0;
    g.road = 0;
    g.qualifying = P(conductor, 0x10140) == DynamicsConductorFreePractice__vtable;
    g.replay = replaying(conductor);
    rules(conductor, &g.rules);
    if (g.rules.penalties && P(conductor, 0xCBD8))
        g.road = gt4_rygar_road(CourseData__getRunway(P(P(conductor, 0xCBD8), 4)), &g.triangles);
    weather(conductor);
    func_00360348(conductor); /* the tyres' sounds for its ground, asked for before the weather was known */
}

static int driven(char *entrant) /* by the player, still racing */
{
    char *b = entrant + BODY;
    return (g.rules.judge || (S8(b, 0x466) == 0 && U8(b, 0x467) == 0)) && U8(b, 0x4B2) == 0;
}

static void penalize(char *entrant, int reason)
{
    if (AutomobileGetCrashPenalty(entrant + BODY) != 0) /* one at a time: a longer one is never cut short */
        return;
    if (reason != CONTACT && gt4_ai_shoved(entrant)) /* (a contact's own fault is judged where it is reported) */
        return;
    AutomobileSetCrashPenalty(entrant + BODY, g.rules.penalties);
    g.reason = g_test_reason = reason;
    g.count++;
    gt4_rygar_log("penalty", kReason[reason], (float)g.rules.penalties, 0.0f);
}

void gt4_rygar_object(void *object) { g.again = rygar_knocked(&g.knocked, object); }

int gt4_rygar_crash(void *car, int kind)
{
    if (P(car, 4) != g.conductor || !g.rules.penalties || !driven(car) || g.out)
        return 0;
    if (kind == 2 && g.again && (!g.replay || g_replay_cones))
        return 0;
    penalize(car, kind == 0 ? WALL : kind == 1 ? CONTACT : CONE);
    return 1;
}

/* Which side of the track's limits a wheel is on: off the paved surface, or on a paved piece the course's map leaves out (a cut).
 * Its contact (0x34 bytes at +0x7B8): +0xC the triangle under it, +0x30 it has none, +0x31 the surface */
static int side(char *entrant, int wheel)
{
    char *c = entrant + 0x7B8 + wheel * 0x34;
    const int triangle = U16(c, 0xC);
    if (U8(c, 0x30))
        return RYGAR_WHEEL_AIR;
    if (func_003F4EA0(c))
        return RYGAR_WHEEL_OUT;
    if (!g.road || triangle >= g.triangles || g.road[triangle] || U8(P(CourseData__getRunway(P(P(g.conductor, 0xCBD8), 4)), 0x78), triangle * 12 + 6))
        return RYGAR_WHEEL_IN; /* (a kerb or a painted line, a surface of its own, counts as the road) */
    return RYGAR_WHEEL_OUT;
}

void gt4_rygar_frame(void *conductor)
{
    char *me;
    int i, on[4];
    double g_now;
    if (conductor != g.conductor || I(conductor, 0xF8A0) < 1)
        return;
    gt4_rygar_weather_frame(conductor);
    if (g.rules.penalties)
    {
        U8(conductor, 0xF860) = 20; /* a car */
        U8(conductor, 0xF861) = 8;  /* a wall */
        U8(conductor, 0xF862) = (u8)g.rules.penalties;
    }
    me = func_0034C190(conductor, 0);
    if (g.end && !--g.end) /* the goal, as at the line: its music, the standings */
        func_0035DF80(P(conductor, 0), 5, 0, 2);
    if (g.out || func_0034C210(conductor))
        return;
    if (!driven(me))
    {
        g.impact.count = 0;
        return;
    }
    if (AutomobileGetCrashPenalty(me + BODY) == 0)
        g.reason = NONE;
    if (g.rules.penalties)
    {
        for (i = 0; i < 4; i++)
            on[i] = side(me, i);
        if (rygar_wheels(&g.wheels, on))
            penalize(me, LIMITS);
    }
    g_now = rygar_impact(&g.impact, &F(me, 0x888));
    if (g_now > g.peak)
        g.peak = (float)g_now;
    if (g.rules.dq && !g.qualifying && g_now * 10.0 >= g.rules.dq && !gt4_ai_shoved(me))
    {
        g.out = 1;
        g.end = DQ_FRAMES;
        g.force = (float)g_now;
        g.reason = g_test_reason = IMPACT;
        gt4_rygar_log("disqualified", "impact", g.force, g.rules.dq / 10.0f);
        func_00343D78(me, 3);
    }
}

int gt4_rygar_out(void *conductor) { return conductor == g.conductor ? g.out - 1 : -1; }

int gt4_rygar_display(void *display, void *message, void *car)
{
    g.message = message;
    g.under[0] = 0;
    (void)display;
    if (P(car, 4) != g.conductor || car != func_0034C190(g.conductor, 0))
        return 0;
    if (g.out)
    {
        const int now = (int)(g.force * 10.0f + 0.5f);
        func_0057DA20(g.under, gt4_rygar_say("dq.under"), now / 10, now % 10, g.rules.dq / 10, g.rules.dq % 10);
        return 1;
    }
    if (g.reason)
        func_0057DA20(g.under, "%s", gt4_rygar_say(kReason[g.reason]));
    return 0;
}
void gt4_rygar_under_is(const char *line) { func_0057DA20(g.under, "%s", line); }
const char *gt4_rygar_under(void *message) { return message == g.message && g.under[0] ? g.under : 0; }

/* The rules a race was driven with, in its replay's header behind the port's own tags (func_0034DB30.cpp:
 * rate +0xC8, start +0xD8, Vspec cars +0xE8, damage +0xF8; 0x108..0x147 = 64 bytes remain): only when it
 * had any, so that a replay without them is what GT4 writes, and plays without them. Older replays saved
 * without full damage had this tag at +0xF8, so loading checks +0x108 first and falls back to +0xF8. */
#define REPLAY_TAG_OFFSET 0x108
#define REPLAY_TAG_LEGACY_OFFSET 0xF8
typedef struct Tag /* fits in 0x108..0x147 (64 bytes) */
{
    char magic[8];
    u8 version, penalties, dq, rolling, room[2]; /* rolling: the start in two files (g_replay_surveyed), and the room they had when it began */
    u8 fresh, cones; /* cones: 1 g_replay_cones, 2 its drivers change to snow tyres (rygar_tyres.c) */
    RygarWeatherSeed weather;
    int check;
} Tag;
typedef char gt4_rygar_tag_fits[REPLAY_TAG_OFFSET + sizeof(Tag) <= 0x148 ? 1 : -1];
static const char kMagic[8] = { 'G', 'T', '4', 'P', 'C', 'R', 'Y', 0 };
static u8 g_room[2], g_replay_room[2];
static int g_replay_surveyed; /* tag.rolling 2: its files went by the road as it is measured; 1, from before that: by g_room alone, and its cars went at full throttle past TCS */
static int check_of(const Tag *t)
{
    unsigned h = 2166136261u;
    int i;
    for (i = 0; i < (int)sizeof *t - 4; i++)
        h = (h ^ ((const u8 *)t)[i]) * 16777619u;
    return (int)h;
}

static const Tag *read_tag(const char *at)
{
    const Tag *t = (const Tag *)at;
    int i, same = 1;
    for (i = 0; i < 8; i++)
        same &= t->magic[i] == kMagic[i];
    return same && t->version == 1 && t->check == check_of(t) ? t : 0;
}

void gt4_rygar_replay_load(const char *replay)
{
    static const Gt4RygarRules none;
    const Tag *t = read_tag(replay + REPLAY_TAG_OFFSET);
    if (!t)
        t = read_tag(replay + REPLAY_TAG_LEGACY_OFFSET);
    g_replay = none;
    if (t)
    {
        g_replay.penalties = t->penalties;
        g_replay.dq = t->dq;
        g_replay.fresh = t->fresh;
        g_replay_cones = t->cones & 1;
        g_replay.start = t->rolling ? GT4_START_ROLLING : GT4_START_GAME;
        g_replay_room[0] = t->room[0];
        g_replay_room[1] = t->room[1];
        g_replay_surveyed = t->rolling == 2;
        gt4_rygar_weather_replay(&t->weather);
    }
    else
        gt4_rygar_weather_replay(&g_none);
    gt4_rygar_tyres_replay_load(t && t->cones & 2);
}
void gt4_rygar_replay_save(char *replay)
{
    static const Tag none;
    Tag *t = (Tag *)(replay + REPLAY_TAG_OFFSET), tag = none;
    u8 room[2];
    int i;
    tag.rolling = (u8)gt4_rygar_roll_room(room);
    if (!g.rules.penalties && !g.rules.dq && !g.rules.fresh && !tag.rolling && !gt4_rygar_weather_kept() && !gt4_rygar_tyres_replay_save())
        return;
    for (i = 0; i < 8; i++)
        tag.magic[i] = kMagic[i];
    tag.version = 1;
    tag.penalties = (u8)g.rules.penalties;
    tag.dq = (u8)g.rules.dq;
    tag.fresh = (u8)g.rules.fresh;
    tag.cones = (u8)((!g.replay || g_replay_cones) | (gt4_rygar_tyres_replay_save() ? 2 : 0));
    tag.room[0] = g_room[0];
    tag.room[1] = g_room[1];
    if (gt4_rygar_weather_kept())
        tag.weather = *gt4_rygar_weather_kept();
    tag.check = check_of(&tag);
    *t = tag;
}

/* After the start is chosen (DynamicsConductor__initialize.cpp). rolls: the race rolls to the line */
void gt4_rygar_start_chosen(void *conductor, int rolls)
{
    static const Gt4RygarRules none;
    Gt4RygarRules r = none;
    const int again = replaying(conductor);
    if (ours(conductor))
        rules(conductor, &r);
    r.start = P(conductor, 0x10140) == DynamicsConductorSinglePlayer__vtable && rolls
        && (r.start == GT4_START_ROLLING || r.files) ? GT4_START_ROLLING : GT4_START_GAME;
    gt4_rygar_roll_begin(r.start == GT4_START_ROLLING ? conductor : 0, again ? g_replay_room : 0, g_replay_surveyed);
    gt4_rygar_roll_room(g_room); /* (as it begins: a wall met on the way changes it) */
    if (!again) /* the race just driven is shown again from memory: nothing is loaded then */
    {
        g_replay = r;
        g_replay_cones = 1;
        g_replay_room[0] = g_room[0];
        g_replay_room[1] = g_room[1];
        g_replay_surveyed = 1;
    }
}
