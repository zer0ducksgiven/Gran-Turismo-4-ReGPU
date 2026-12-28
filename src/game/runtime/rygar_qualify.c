/* Rygar Edition's qualifying (include/rygar.h): which command Start gives before a race, and the grid by the session's times.
 *
 * GT4 has the session (RaceFreePractice, the championship page's Free Qualify); the two career controllers run it
 * (func_00113B48, func_00118EF0). It is asked for once an attempt: at a new event or round, and again after Retry. Leaving it
 * without a lap still opens the race, from the last place. B-Spec has no session and starts last.
 * Adapted from the PS2 mod's rygar_qualify.c by its author's permission.
 */
#include "../include/grid_ext.h"
#include "../include/rygar.h"

#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define NO_LAP 0x157529FFu
#define SLOT 0x3444   /* an entry's place on the grid, 0 first */
#define RECORD 0x1158 /* its best sectors and, at +0x40, its best lap: a session starts from them */

extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern const char *func_004472A0(void *spec); /* the course's name */
extern int func_0035E3F0(void *car); /* its best lap in ms */
extern void func_003BB858(void *record); /* clears one */
extern void RaceOrganization__movePosition(void *race, int from, int to);

static struct
{
    int asked, done; /* the event has a session, and it is behind us */
    int player;      /* the player's place from it, 1 first */
    int n, lap[GT4_GRID_MAX]; /* the laps in the grid's order, 0: none */
} g;

static int entries(char *race) { return I(P(race, 0x60), 0); }
static char *entry(char *race, int i) { return P(P(P(race, 0x60), 8), i * 4); }
static int timed(unsigned ms) { return ms > 0 && ms < NO_LAP; }

/* A new event, round or attempt; 0: the event is left. (It is also where an event's weather begins and ends.) */
void gt4_rygar_qualify_reset(void *race)
{
    Gt4RygarRules r;
    r.qualifying = 0;
    if (race)
        gt4_rygar_rules(SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)), &r);
    gt4_rygar_weather_event(race ? SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)) : 0);
    g.asked = r.qualifying && gt4_rygar_qualify_on(func_004472A0(P(race, 0x70)));
    g.done = g.player = g.n = 0;
}
/* What Start does now: 1 the session, 0 the race */
int gt4_rygar_qualify_due(void) { return g.asked && !g.done; }
int gt4_rygar_qualify_asked(void) { return g.asked; }
int gt4_rygar_qualify_place(void) { return g.player; }
int gt4_rygar_qualify_time(int place) { return place > 0 && place <= g.n ? g.lap[place - 1] : 0; }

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

/* Its place on the grid, 0 first: equal times keep the order of the entries, as func_003EE808 does for a championship */
static int place_of(void *race, int i, int n)
{
    const unsigned mine = gt4_rygar_qualify_lap(race, i);
    int j, place = 0;
    for (j = 0; j < n; j++)
    {
        const unsigned other = gt4_rygar_qualify_lap(race, j);
        place += other < mine || (other == mine && j < i);
    }
    return place;
}

/* After it, while its cars are still there. 1: a grid is to be made */
int gt4_rygar_qualify_end(void *race)
{
    int i, laps = 0;
    if (!g.asked)
        return gt4_rygar_qualify_lap(race, 0) != NO_LAP; /* GT4's own Free Qualify */
    g.done = 1;
    g.n = entries((char *)race) < GT4_GRID_MAX ? entries((char *)race) : GT4_GRID_MAX;
    for (i = 0; i < g.n; i++)
    {
        const unsigned ms = gt4_rygar_qualify_lap(race, i);
        const int place = place_of(race, i, g.n);
        g.lap[place] = timed(ms) ? (int)ms : 0;
        laps += timed(ms);
        if (i == 0)
            g.player = place + 1;
    }
    gt4_rygar_log("qualifying", "seconds, place", (float)g.lap[g.player - 1] / 1000.0f, (float)g.player);
    gt4_rygar_log("qualifying", "cars with a lap", (float)laps, (float)g.n);
    return 1;
}

/* The grid of a single event (a championship's: func_003EE808) */
void gt4_rygar_qualify_grid(void *race)
{
    int i, place[GT4_GRID_MAX];
    for (i = 0; i < g.n; i++)
        place[i] = place_of(race, i, g.n);
    for (i = 0; i < g.n; i++)
        I(entry((char *)race, i), SLOT) = place[i];
}

/* Skipping qualifying or driving in B-Spec, even after a session */
void gt4_rygar_qualify_last(void *race)
{
    if (g.asked)
        RaceOrganization__movePosition(race, I(entry((char *)race, 0), SLOT), entries((char *)race) - 1);
}
