/* Rygar Edition's rules as plain arithmetic (docs/RYGAR-EDITION-PLAN.md, section 5): shared by the game's side
 * (src/game/runtime/rygar_race.c), the host's (src/hal/rygar) and the unit tests. No game memory, no state of its own.
 * Adapted from the PS2 mod "Gran Turismo 4 Rygar Edition" 1.3.3 (rygar_dq.c, track_studio/rules.py) by its author's
 * permission (appendix B of the plan). */
#ifndef GT4_RYGAR_RULES_H
#define GT4_RYGAR_RULES_H

/* Credits for a finishing place (0 first): the top three get the multiplier (in tenths, 15: x1.5), the others nothing.
 * Rounded half up to 100 Cr, as 1.3.3's prizes are (500 Cr. at x1.5: 800). */
static inline long long rygar_times(long long credits, int tenths)
{
    return credits <= 0 ? credits : (credits * tenths + 500) / 1000 * 100;
}
static inline long long rygar_prize(long long credits, unsigned place, int tenths)
{
    return place < 3 ? rygar_times(credits, tenths) : 0;
}

/* The four-wheel rule (decision 50): a wheel in the air keeps the side it had when it last touched the ground, so a jump that
 * starts inside is judged where it lands. All four outside is one penalty, and another only after a wheel came back in. */
enum { RYGAR_WHEEL_IN, RYGAR_WHEEL_OUT, RYGAR_WHEEL_AIR };
typedef struct RygarWheelRule
{
    unsigned char outside[4];
    unsigned char penalised;
} RygarWheelRule;
static inline int rygar_wheels(RygarWheelRule *r, const int side[4]) /* 1: a penalty now */
{
    int i, air = 0, out = 0;
    for (i = 0; i < 4; i++)
    {
        if (side[i] == RYGAR_WHEEL_AIR)
            air++;
        else
            r->outside[i] = side[i] == RYGAR_WHEEL_OUT;
        out += r->outside[i];
    }
    if (out < 4)
    {
        r->penalised = 0;
        return 0;
    }
    if (r->penalised || air == 4)
        return 0;
    r->penalised = 1;
    return 1;
}

/* The hardest slowing-down along the way the car was going, in g, over 6 game frames (60 a second, whatever the physics
 * rate). A hit from behind speeds the car up and one from the side is across it, so neither counts. */
#define RYGAR_DQ_WINDOW 6
typedef struct RygarImpact
{
    double last[3], vel[RYGAR_DQ_WINDOW + 1][3];
    int count, head;
} RygarImpact;
static inline double rygar_root(float x) { return x > 0.0f ? __builtin_sqrtf(x) : 0.0f; }
static inline double rygar_impact(RygarImpact *w, const float pos[3])
{
    double d[3], moved = 0, speed2 = 0, dot = 0, *v, *old;
    int i;
    for (i = 0; i < 3; i++)
    {
        d[i] = pos[i] - w->last[i];
        moved += d[i] * d[i];
        w->last[i] = pos[i];
    }
    if (w->count && moved > 9.0) /* 3 m in a frame: put there, not driven */
        w->count = 0;
    if (!w->count++)
        return 0;
    w->head = (w->head + 1) % (RYGAR_DQ_WINDOW + 1);
    v = w->vel[w->head];
    for (i = 0; i < 3; i++)
        v[i] = d[i] * 60.0;
    if (w->count < RYGAR_DQ_WINDOW + 2)
        return 0;
    w->count = RYGAR_DQ_WINDOW + 2;
    old = w->vel[(w->head + 1) % (RYGAR_DQ_WINDOW + 1)];
    for (i = 0; i < 3; i++)
    {
        speed2 += old[i] * old[i];
        dot += old[i] * v[i];
    }
    if (speed2 < 25.0) /* below 18 km/h nothing is judged */
        return 0;
    return (speed2 - dot) / rygar_root((float)speed2) * (60.0 / RYGAR_DQ_WINDOW / 9.80665);
}

/* The course's movable objects (pylons) that a car has run into, whoever drove it: they no longer stand where the course has them, so
 * hitting one again is nobody's fault. GT4 has room for 160 on a course */
#define RYGAR_OBJECTS 160
typedef struct RygarKnocked
{
    const void *object[RYGAR_OBJECTS];
    int count;
} RygarKnocked;
static inline int rygar_knocked(RygarKnocked *k, const void *object) /* it is hit now. 1: not for the first time */
{
    int i;
    for (i = 0; i < k->count; i++)
        if (k->object[i] == object)
            return 1;
    if (k->count < RYGAR_OBJECTS)
        k->object[k->count++] = object;
    return 0;
}

/* The rules of the race being set up, fixed when it starts (a championship's when the championship does) */
typedef struct Gt4RygarRules
{
    int penalties;   /* a penalty's seconds; 0: none */
    int dq;          /* the impact that disqualifies, in tenths of a g; 0: none */
    int start;       /* GT4_START_*: the cup's own start; 0: the course's */
    int files;       /* a start that rolls does so in two files (on tarmac) */
    int fresh;       /* no tyre wear and no fuel use */
    int qualifying;  /* the event has a qualifying session */
    int judge;       /* tests (GT4_RYGAR_JUDGE): the player's car is judged on autopilot too */
} Gt4RygarRules;
#endif
