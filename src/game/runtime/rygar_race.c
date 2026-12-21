/* Rygar Edition in the race (include/rygar.h): penalties with their reason, track limits, disqualification, the cups' starts.
 *
 * GT4 has the penalty itself: a car's seconds (AutomobileSetCrashPenalty), counted down in game frames while its engine is
 * held back, the message, and the limits a contact must pass (the conductor's +0xF860 a car, +0xF861 a wall, +0xF862 the
 * seconds). Everything here counts game frames, whatever the physics rate is, and only for the player's own driving: not
 * under B-Spec, on autopilot or past the line. In a replay the race's rules come from its header and the same things happen
 * at the same frames, as its physics do.
 */
#include "../include/rygar.h"
#include "../include/rygar_rules.h"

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
static const char *const kReason[] = { "", "Contact", "Wall", "Cone", "Track limits", "" };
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
    int reason;
    int out, end; /* the car disqualified (its place in the entry list + 1), the frames until its race ends */
    float force;
    float peak;  /* the hardest impact so far */
    int count;   /* penalties given */
    char *message;
    char under[64];
} g;
static Gt4RygarRules g_replay; /* the rules the replay last loaded was driven with */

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

static void rules(char *conductor, Gt4RygarRules *to)
{
    static const Gt4RygarRules none;
    char *race = P(conductor, 0);
    const int type = DynamicsConductor__getCourseType(conductor);
    *to = none;
    if (!ours(conductor) || !race || !P(race, 0x70))
        return;
    if (replaying(conductor))
        *to = g_replay;
    else
        gt4_rygar_rules(SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)), to);
    if (type == 2 || type == 3) /* dirt and snow: GT4's own rules */
        to->penalties = to->dq = 0;
}

int gt4_rygar_start(void *conductor)
{
    Gt4RygarRules r;
    if (P(conductor, 0x10140) != DynamicsConductorSinglePlayer__vtable || replaying(conductor))
        return 0; /* (a replay has its own: gt4port_start_used) */
    rules(conductor, &r);
    return r.start;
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
    g.road = 0;
    g.qualifying = P(conductor, 0x10140) == DynamicsConductorFreePractice__vtable;
    g.replay = replaying(conductor);
    rules(conductor, &g.rules);
    if (g.rules.penalties && P(conductor, 0xCBD8))
        g.road = gt4_rygar_road(CourseData__getRunway(P(P(conductor, 0xCBD8), 4)), &g.triangles);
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
    AutomobileSetCrashPenalty(entrant + BODY, g.rules.penalties);
    g.reason = g_test_reason = reason;
    g.count++;
    gt4_rygar_log("penalty", kReason[reason], (float)g.rules.penalties, 0.0f);
}

int gt4_rygar_crash(void *car, int kind)
{
    if (P(car, 4) != g.conductor || !g.rules.penalties || !driven(car) || g.out)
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
    if (g.rules.dq && !g.qualifying && g_now * 10.0 >= g.rules.dq)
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
        func_0057DA20(g.under, "Impact %d.%d g, limit %d.%d g", now / 10, now % 10, g.rules.dq / 10, g.rules.dq % 10);
        return 1;
    }
    if (g.reason)
        func_0057DA20(g.under, "%s", kReason[g.reason]);
    return 0;
}
const char *gt4_rygar_under(void *message) { return message == g.message && g.under[0] ? g.under : 0; }

/* The rules a race was driven with, in its replay's header behind the port's own tags (func_0034DB30.cpp): only when it had any,
 * so that a replay without them is what GT4 writes, and plays without them */
typedef struct Tag
{
    char magic[8];
    u8 version, penalties, dq, weather;
    int check;
} Tag;
static const char kMagic[8] = { 'G', 'T', '4', 'P', 'C', 'R', 'Y', 0 };
static int check_of(const Tag *t) { return (t->version | t->penalties << 8 | t->dq << 16 | t->weather << 24) ^ 0x5A17C0DE; }

void gt4_rygar_replay_load(const char *replay)
{
    static const Gt4RygarRules none;
    const Tag *t = (const Tag *)(replay + 0xF8);
    int i, same = 1;
    for (i = 0; i < 8; i++)
        same &= t->magic[i] == kMagic[i];
    g_replay = none;
    if (same && t->version == 1 && t->check == check_of(t))
    {
        g_replay.penalties = t->penalties;
        g_replay.dq = t->dq;
    }
}
void gt4_rygar_replay_save(char *replay)
{
    Tag *t = (Tag *)(replay + 0xF8);
    int i;
    if (!g.rules.penalties && !g.rules.dq)
        return;
    for (i = 0; i < 8; i++)
        t->magic[i] = kMagic[i];
    t->version = 1;
    t->penalties = (u8)g.rules.penalties;
    t->dq = (u8)g.rules.dq;
    t->weather = 0;
    t->check = check_of(t);
}
