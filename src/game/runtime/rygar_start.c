/* Rygar Edition's rolling start (include/rygar.h; docs/RYGAR-EDITION-PLAN.md, 5.6): the field runs up to the line in two files at
 * 30 km/h, and every car accelerates at once, 25 m before it.
 *
 * GT4 rolls its cars up in one file at 80 km/h and lets each go three seconds before the line. The files are driven by its own computer
 * driver: it follows line 6 of the course (the racing line) and what it aims at is moved sideways, so its steering, look-ahead and speed
 * control stay the game's. After the line a rival's file fades out while nobody of the other one is beside it.
 * Adapted from the PS2 mod's rygar_hook.c by its author's permission. */
#include "../include/grid_ext.h"
#include "../include/rygar.h"
#include "../include/ai_race.h"
#include "../include/race_options.h"

typedef unsigned char u8;
typedef signed char s8;
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define BODY 0x104      /* an entrant's car: +0 x, +4 y, +0x440 its index, +0x448 the tick's seconds, +0x467 1 on autopilot, +0x494 its throttle, */
#define LAP 0x4AC       /* +0x4A4 how far it is round the course, +0x570 its heading */
#define LINE 6

extern char *func_0034C190(void *conductor, int i);
extern float DynamicsConductor__GetCourseLength(void *conductor);
extern const char *func_004472A0(void *spec); /* the course's name */
extern float func_0057D1F0(float), func_0057D2B8(float); /* cos, sin */
extern float func_004649F0(void *course, int line, int start, float *x, float *y, float *z, float distance); /* a point of a line; its heading */

#define FRONT (-120)      /* the first row, metres from the line */
#define ROW_GAP 16        /* metres between rows; the second file stands half of it behind the first */
#define ROW_GAP_LEAST 10  /* on a grid bigger than GT4's */
#define SPEED 30          /* km/h */
#define GO 25.0f          /* everyone accelerates once the first car is this near the line */
#define HALF_WIDTH 2.25f  /* a file's way from the racing line */
/* After the line a rival keeps to its file for HOLD plus 0 to HOLD_SPREAD - 1 metres, then comes back to the line over FADE metres, while
 * no car of the other file is beside it: the one behind gives way. Past FORCE metres it comes back all the same. */
#define HOLD 15.0f
#define HOLD_SPREAD 30
#define FADE 100.0f
#define FORCE 250.0f
#define CLEAR_AHEAD 8.0f
#define CLEAR_BEHIND 6.0f
/* The room each file has beside the racing line, which can run near a wall (the Nordschleife's start: 1.5 m on one side). A car that stays
 * STUCK short of its file for STUCK_S seconds has met one: its side's room becomes what it reached, and both files move over. It is kept
 * for the course's next start, and in a replay's header, in ROOM_STEP metres. */
#define ROOM 9.0f
#define ROOM_STEP 0.05f
#define STUCK 0.6f
#define STUCK_S 0.8f
#define WALL_GAP 0.3f

/* Two layouts whose road does not allow the usual grid: Autumn Ring Mini reversed has a raised island 1.95 m beside the racing line, 52 m
 * before the start, and a last corner 1 to 3 m wide on that side; Costa di Amalfi reversed has house walls at 3.5 m. */
static const struct { const char *course; int front; float room; } kNarrow[] = { { "r_mini", -75, 0.5f }, { "r_capri", -99, 0.5f } };

static struct
{
    void *conductor; /* the race that starts this way */
    int cars, front, gap, go, legacy_go;
    float room[2];   /* side -1's, side +1's */
    char course[32]; /* theirs */
    s8 side[GT4_GRID_MAX];
    float fade[GT4_GRID_MAX], last[GT4_GRID_MAX]; /* 1 in its file, 0 on the line; its progress when that last changed */
    float best[GT4_GRID_MAX], stuck[GT4_GRID_MAX];
} g;

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* A file's way from the racing line, signed: both move over where one side has no room for it */
static float lane(int side)
{
    const float minus = g.room[0], plus = g.room[1];
    float at = side * HALF_WIDTH;
    if (plus < HALF_WIDTH)
        at -= HALF_WIDTH - plus;
    if (minus < HALF_WIDTH)
        at += HALF_WIDTH - minus;
    return side > 0 && at > plus ? plus : side < 0 && at < -minus ? -minus : at;
}

/* conductor: a race set up, before its cars are put on the grid; 0: another start. room: a replay's, else 0 */
void gt4_rygar_roll_begin(void *conductor, const u8 *room, int legacy_go)
{
    const char *course;
    int i, rows;
    float length;
    g.conductor = conductor;
    g.legacy_go = legacy_go != 0;
    if (!conductor)
        return;
    course = func_004472A0(P(P(conductor, 0), 0x70));
    g.cars = I(conductor, 0xF8A0);
    if (g.cars > GT4_GRID_MAX)
        g.cars = GT4_GRID_MAX;
    g.go = 0;
    g.front = FRONT;
    if (!same(course, g.course))
    {
        for (i = 0; i < 31 && course[i]; i++)
            g.course[i] = course[i];
        g.course[i] = 0;
        g.room[0] = g.room[1] = ROOM;
    }
    for (i = 0; i < (int)(sizeof kNarrow / sizeof kNarrow[0]); i++)
        if (same(course, kNarrow[i].course))
        {
            g.front = kNarrow[i].front;
            if (g.room[1] > kNarrow[i].room)
                g.room[1] = kNarrow[i].room;
        }
    for (i = 0; room && i < 2; i++)
        g.room[i] = room[i] * ROOM_STEP;
    /* a big grid's rows close up so that the last stays within two fifths of the course */
    rows = (g.cars + 1) / 2;
    length = DynamicsConductor__GetCourseLength(conductor);
    g.gap = ROW_GAP;
    while (g.gap > ROW_GAP_LEAST && rows * g.gap - g.front > length * 0.4f)
        g.gap--;
    for (i = 0; i < GT4_GRID_MAX; i++)
    {
        g.side[i] = 0;
        g.fade[i] = 1.0f;
        g.last[i] = g.stuck[i] = 0.0f;
        g.best[i] = -100.0f;
    }
    /* GT4's own values for a rolling start: the first car's metres, the speed, the metres between cars */
    S16(conductor, 0xF884) = (short)g.front;
    U8(conductor, 0xF886) = SPEED;
    U8(conductor, 0xF887) = (u8)(g.gap / 2);
    gt4_dbg("rygar: rolling start in two files: %d cars, rows %d m apart from %d m, room %d and %d cm", g.cars, g.gap, g.front, (int)(g.room[0] * 100.0f), (int)(g.room[1] * 100.0f));
}
int gt4_rygar_roll_room(u8 room[2]) /* 1: the race started this way; the room its files had */
{
    int i;
    for (i = 0; g.conductor && i < 2; i++)
        room[i] = (u8)(g.room[i] / ROOM_STEP + 0.5f);
    return g.conductor != 0;
}

/* Its place on the grid, 0 first: the metres from the line, and how far beside the racing line */
int gt4_rygar_roll_place(void *conductor, int car, int place, int *distance, float *beside)
{
    if (!g.conductor || conductor != g.conductor || car < 0 || car >= GT4_GRID_MAX)
        return 0;
    g.side[car] = place & 1 ? -1 : 1;
    *distance = g.front - place / 2 * g.gap - (place & 1) * (g.gap / 2);
    *beside = lane(g.side[car]);
    return 1;
}

static int index_of(const char *car) { return U8(car, BODY + 0x440); }
static int ours(const char *car) { return g.conductor && P(car, 4) == g.conductor && index_of(car) < g.cars && g.side[index_of(car)]; }
static int rolling(const char *car) { return U8(car, BODY + 0x467) == 1 && S16(car, BODY + LAP) == 0; }
static int fading(const char *car) { return !gt4_ai_on(P(car, 4)) && S16(car, BODY + LAP) == 1 && U8(car, BODY + 0x466) != 0 && g.fade[index_of(car)] > 0.0f; }
static float progress(const char *car, float length) /* metres from the line, below 0 on the run-up */
{
    return (S16(car, BODY + LAP) - 1) * length + F(car, BODY + 0x4A4);
}

static float fade(const char *car)
{
    const int me = index_of(car);
    const float length = DynamicsConductor__GetCourseLength(g.conductor), at = progress(car, length);
    float step = at - g.last[me];
    int i;
    if (step <= 0.0f)
        return g.fade[me]; /* (the driver asks several times a tick) */
    g.last[me] = at;
    if (step > 10.0f)
        step = 10.0f;
    if (at < HOLD + (float)(me * 37 % HOLD_SPREAD))
        return g.fade[me];
    for (i = 0; at < FORCE && i < g.cars; i++)
    {
        const char *other = func_0034C190(g.conductor, i);
        const float ahead = progress(other, length) - at;
        if (i != me && g.side[i] == -g.side[me] && ahead > -CLEAR_BEHIND && ahead < CLEAR_AHEAD)
            return g.fade[me];
    }
    g.fade[me] -= step / FADE;
    if (g.fade[me] < 0.0f)
        g.fade[me] = 0.0f;
    return g.fade[me];
}
/* How far beside the racing line this car is to drive now */
static float beside(const char *car)
{
    if (!ours(car))
        return 0.0f;
    if (rolling(car))
        return lane(g.side[index_of(car)]);
    return fading(car) ? lane(g.side[index_of(car)]) * fade(car) : 0.0f;
}

/* The computer driver looked at a point of its line, relative to its car (func_00464868): the same point of its file */
static const char *g_driving;
void gt4_rygar_roll_aim(const char *car, int line, float *x, float *y)
{
    float by;
    g_driving = 0;
    if (line != LINE || (by = beside(car)) == 0.0f)
        return;
    g_driving = car;
    *x += by * func_0057D1F0(F(car, BODY + 0x570));
    *y += by * func_0057D2B8(F(car, BODY + 0x570));
}
/* ...and at the line's own point beside its car (func_004649F0) */
void gt4_rygar_roll_point(int line, float distance, float heading, float *x, float *y)
{
    float by;
    if (line != LINE || !g_driving || F(g_driving, BODY + 0x4A4) != distance || (by = beside(g_driving)) == 0.0f)
        return;
    *x += by * func_0057D1F0(heading);
    *y += by * func_0057D2B8(heading);
}
/* It wants another line to drive (to overtake): not while it is in a file */
int gt4_rygar_roll_keeps(const char *car, int line) { return line != LINE && line != 7 && beside(car) != 0.0f; }

static void learn_room(const char *car)
{
    const int me = index_of(car), side = g.side[me];
    float x, y, z, heading, reached, room;
    const char *hold = g_driving;
    g_driving = 0;
    heading = func_004649F0((char *)g.conductor + 0xDA50, LINE, 0, &x, &y, &z, F(car, BODY + 0x4A4));
    g_driving = hold;
    reached = side * ((F(car, BODY) - x) * func_0057D1F0(heading) + (F(car, BODY + 4) - y) * func_0057D2B8(heading));
    if (side * lane(side) - reached <= STUCK || reached > g.best[me] + 0.1f) /* in its file, or still on its way there */
    {
        g.best[me] = reached;
        g.stuck[me] = 0.0f;
        return;
    }
    if ((g.stuck[me] += F(car, BODY + 0x448)) < STUCK_S)
        return;
    g.stuck[me] = 0.0f;
    room = reached > WALL_GAP ? reached - WALL_GAP : 0.0f;
    if (room < g.room[side > 0])
    {
        g.room[side > 0] = (float)(int)(room / ROOM_STEP) * ROOM_STEP;
        gt4_dbg("rygar: rolling start: car %d has %d cm beside the line on side %d", me, (int)(room * 100.0f), side);
    }
}

/* The run-up's speed limit (func_003F7880): -1 GT4's own way, 0 none, else km/h */
int gt4_rygar_roll_pace(char *car)
{
    float length;
    int i;
    if (!ours(car) || !rolling(car))
        return -1;
    length = DynamicsConductor__GetCourseLength(g.conductor);
    for (i = 0; !g.go && i < g.cars; i++)
    {
        const char *other = func_0034C190(g.conductor, i);
        if (g.side[i] && (S16(other, BODY + LAP) > 0 || length - F(other, BODY + 0x4A4) <= GO))
            g.go = 1;
    }
    if (g.go)
    {
        /* func_003F7880 runs after func_003F7828 (autopilot TCS/ASM) inside func_003F79A0; returning 0 lifts the
         * 30 km/h cap while keeping autopilot's own throttle, braking and TCS intact. Only replays saved before
         * this fix (legacy_go) still force raw full throttle here. */
        if (g.legacy_go)
            F(car, BODY + 0x494) = 1.0f;
        return 0;
    }
    learn_room(car);
    return SPEED;
}

/* The first car crossed the line: 1 when every other one is let go with it */
int gt4_rygar_roll_all(void *conductor) { return g.conductor && conductor == g.conductor; }
