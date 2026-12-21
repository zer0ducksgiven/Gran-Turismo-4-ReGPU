/* Rygar Edition's qualifying (include/rygar.h): which command Start gives before a race, and the grid by the session's times.
 *
 * GT4 has the session (RaceFreePractice, the championship page's Free Qualify); the two career controllers run it
 * (func_00113B48, func_00118EF0). It is asked for once an attempt: at a new event or round, and again after Retry. Leaving it
 * without a lap still opens the race, from the last place. B-Spec has no session and starts last.
 * Adapted from the PS2 mod's rygar_qualify.c by its author's permission.
 */
#include "../include/rygar.h"

#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define NO_LAP 0x157529FFu
#define SLOT 0x3444   /* an entry's place on the grid, 0 first */
#define RECORD 0x1158 /* its best sectors and, at +0x40, its best lap: a session starts from them */

extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern int func_0035E3F0(void *car); /* its best lap in ms */
extern void func_003BB858(void *record); /* clears one */
extern void RaceOrganization__movePosition(void *race, int from, int to);

static struct
{
    int asked, done; /* the event has a session, and it is behind us */
    int time, place; /* the player's (0: no lap) */
} g;

static int entries(char *race) { return I(P(race, 0x60), 0); }
static char *entry(char *race, int i) { return P(P(P(race, 0x60), 8), i * 4); }
static int timed(unsigned ms) { return ms > 0 && ms < NO_LAP; }

/* A new event, round or attempt */
void gt4_rygar_qualify_reset(void *race)
{
    Gt4RygarRules r;
    gt4_rygar_rules(SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)), &r);
    g.asked = r.qualifying;
    g.done = g.time = g.place = 0;
}
/* What Start does now: 1 the session, 0 the race */
int gt4_rygar_qualify_due(void) { return g.asked && !g.done; }
int gt4_rygar_qualify_time(void) { return g.time; }
int gt4_rygar_qualify_place(void) { return g.place; }

/* Before the session: only laps of this one count */
void gt4_rygar_qualify_begin(void *race)
{
    int i;
    for (i = 0; g.asked && i < entries((char *)race); i++)
        func_003BB858(entry((char *)race, i) + RECORD);
}

/* An entry's lap as the grid is made from it: a player without one behind everybody */
unsigned gt4_rygar_qualify_lap(void *race, int i)
{
    const unsigned ms = (unsigned)func_0035E3F0(P(entry((char *)race, i), 0x18));
    return timed(ms) ? ms : g.asked && i == 0 ? 0xFFFFFFFFu : g.asked ? NO_LAP : ms;
}

/* After it, while its cars are still there. 1: a grid is to be made */
int gt4_rygar_qualify_end(void *race)
{
    const unsigned ms = gt4_rygar_qualify_lap(race, 0);
    int i, n = 0;
    if (!g.asked)
        return ms != NO_LAP; /* GT4's own Free Qualify */
    g.done = 1;
    g.time = timed(ms) ? (int)ms : 0;
    g.place = 1;
    for (i = 1; i < entries((char *)race); i++)
    {
        const unsigned t = gt4_rygar_qualify_lap(race, i);
        g.place += t < ms;
        n += timed(t) != 0;
    }
    gt4_rygar_log("qualifying", timed(ms) ? "seconds and place" : "no lap: last", (float)g.time / 1000.0f, (float)g.place);
    gt4_rygar_log("qualifying", "rivals with a lap", (float)n, (float)(entries((char *)race) - 1));
    return 1;
}

/* The grid of a single event (a championship's: func_003EE808). Equal times keep the order of the entries. */
void gt4_rygar_qualify_grid(void *race)
{
    unsigned lap[64];
    int i, j, n = entries((char *)race);
    if (n > 64)
        n = 64;
    for (i = 0; i < n; i++)
        lap[i] = gt4_rygar_qualify_lap(race, i);
    for (i = 0; i < n; i++)
    {
        int place = 0;
        for (j = 0; j < n; j++)
            place += lap[j] < lap[i] || (lap[j] == lap[i] && j < i);
        I(entry((char *)race, i), SLOT) = place;
    }
}

/* B-Spec: last, also after a session */
void gt4_rygar_qualify_bspec(void *race)
{
    if (g.asked)
        RaceOrganization__movePosition(race, I(entry((char *)race, 0), SLOT), entries((char *)race) - 1);
}
