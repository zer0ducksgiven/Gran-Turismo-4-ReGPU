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
#include "../include/ai_driver.h"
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
extern char *CourseData__getRunway(void *data);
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
/* The room each file has beside the racing line, which can run near a wall (the Nordschleife's start: 1.5 m on one side). It is measured
 * on the course's mesh, as our drivers' road is (src/hal/ai_road.h), every SURVEY metres from behind the last row to where the files have
 * come together: half a car (BODY_HALF) stays clear of the road's edge, no file cuts into a bend tighter than TIGHT + 2.25 * TIGHTER metres,
 * and the files draw in EARLY metres before the narrow place, by SLANT a metre. Both move over where one side has no room, and where the
 * road is too narrow for two they drive one behind the other, the second file's cars half a row back as they are.
 * What the mesh doesn't show (a barrier that is one of the course's objects) is found by driving: a car that stays STUCK short of its file
 * for STUCK_S seconds on a straight has met one: its side's room becomes what it reached. That is kept for the course's next start, and in a replay's
 * header, in ROOM_STEP metres. (A replay from before the measuring has no survey: GT4_ROLL_FIRST.) */
#define SURVEY 2.0f
#define POINTS 768
#define BEYOND 360.0f
#define BODY_HALF 1.2f
#define TIGHT 12.0f
#define TIGHTER 4.0f
#define EARLY 10.0f
#define SLANT 0.1f
#define ROOM 9.0f
#define ROOM_STEP 0.05f
#define STUCK 0.6f
#define STUCK_S 0.8f
#define WALL_GAP 0.3f
#define AHEAD 5 /* times 4 m */

/* Two layouts whose road does not allow the usual grid: Autumn Ring Mini reversed has a raised island 1.95 m beside the racing line, 52 m
 * before the start, and a last corner 1 to 3 m wide on that side; Costa di Amalfi reversed has house walls at 3.5 m. */
static const struct { const char *course; int front; float room; } kNarrow[] = { { "r_mini", -75, 0.5f }, { "r_capri", -99, 0.5f } };

static struct
{
    void *conductor; /* the race that starts this way */
    int cars, front, gap, go, legacy_go;
    float room[2];   /* side -1's, side +1's */
    int way;                    /* GT4_ROLL_*: how this race's files go */
    int points, over;           /* the road is measured, at so many points; nobody is in a file any more */
    float from, step;           /* where the first is, metres from the line, and how far apart they are */
    char course[32]; /* theirs */
    s8 side[GT4_GRID_MAX];
    float fade[GT4_GRID_MAX], last[GT4_GRID_MAX]; /* 1 in its file, 0 on the line; its progress when that last changed */
    float best[GT4_GRID_MAX], stuck[GT4_GRID_MAX], file[GT4_GRID_MAX];
} g;

static AiStation g_road[POINTS];
static const char *g_driving;   /* the car whose driver looks at its file */
static float g_room[2][POINTS]; /* side -1's, side +1's there; below 0: the line itself is that much too near the edge */

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* A file's way from the racing line, signed, at metres from the line: both move over where one side has no room for it */
static float lane(int side, float where)
{
    float minus = g.room[0], plus = g.room[1];
    float at = side * HALF_WIDTH;
    if (g.points)
    {
        const float p = ai_clamp((where - g.from) / g.step, 0.0f, (float)(g.points - 2));
        const int i = (int)p;
        minus = ai_min(minus, g_room[0][i] + (g_room[0][i + 1] - g_room[0][i]) * (p - i));
        plus = ai_min(plus, g_room[1][i] + (g_room[1][i + 1] - g_room[1][i]) * (p - i));
        if (minus + plus < 0.0f) /* no room for a car: down the middle */
            return (plus - minus) * 0.5f;
    }
    if (plus < HALF_WIDTH)
        at -= HALF_WIDTH - plus;
    if (minus < HALF_WIDTH)
        at += HALF_WIDTH - minus;
    return side > 0 && at > plus ? plus : side < 0 && at < -minus ? -minus : at;
}

/* The road there is for the files. Once the course's lines are there, before the first car is put on the grid */
static void survey(void)
{
    char *conductor = (char *)g.conductor;
    const float length = DynamicsConductor__GetCourseLength(conductor), to = ai_min(BEYOND, length * 0.4f);
    const int early = (int)(EARLY / SURVEY);
    float least = 99.0f;
    int i, k, side;
    g.points = 0;
    if (!P(conductor, 0xCBD8))
        return;
    g.from = (float)(g.front - ((g.cars + 1) / 2) * g.gap) - 20.0f;
    g.step = ai_max(SURVEY, (to - g.from) / (POINTS - 1));
    g.points = (int)((to - g.from) / g.step) + 1;
    for (i = 0; i < g.points; i++)
    {
        AiStation *a = g_road + i;
        float s = g.from + i * g.step;
        if (s < 0.0f)
            s += length;
        a->heading = func_004649F0(conductor + 0xDA50, LINE, 0, &a->x, &a->y, &a->z, s);
        a->minus = a->plus = 0.0f;
    }
    gt4_ai_road(CourseData__getRunway(P(P(conductor, 0xCBD8), 4)), g_road, g.points, 0);
    for (i = 0; i < g.points; i++)
    {
        const int a = i > 1 ? i - 2 : 0, b = i < g.points - 2 ? i + 2 : g.points - 1;
        const float bend = ai_turn(g_road[a].heading, g_road[b].heading) / ((b - a) * g.step); /* above 0 to the left */
        const float within = bend == 0.0f ? ROOM : ai_max((1.0f / ai_abs(bend) - TIGHT) / TIGHTER, 0.0f);
        g_room[0][i] = ai_min(g_road[i].minus - BODY_HALF, bend > 0.0f ? within : ROOM);
        g_room[1][i] = ai_min(g_road[i].plus - BODY_HALF, bend < 0.0f ? within : ROOM);
    }
    for (side = 0; side < 2; side++)
    {
        float *r = g_room[side];
        for (i = 0; i < g.points; i++) /* a car steers for a point ahead of it: it draws in before */
            for (k = 1; k <= early && i + k < g.points; k++)
                r[i] = ai_min(r[i], r[i + k]);
        for (i = 1; i < g.points; i++)
            r[i] = ai_min(r[i], r[i - 1] + SLANT * g.step);
        for (i = g.points - 2; i >= 0; i--)
            r[i] = ai_min(r[i], r[i + 1] + SLANT * g.step);
    }
    for (i = 0; i < g.points; i++)
        least = ai_min(least, g_room[0][i] + g_room[1][i]);
    gt4_dbg("rygar: rolling start: the road measured at %d points from %d m, room for the files %d cm apart at least", g.points, (int)g.from, (int)(least * 100.0f));
}

/* conductor: a race set up, before its cars are put on the grid; 0: another start. room: a replay's, else 0; way: how that one's files went */
void gt4_rygar_roll_begin(void *conductor, const u8 *room, int way)
{
    const char *course;
    int i, rows;
    float length;
    g.conductor = conductor;
    g_driving = 0;
    g.points = g.over = 0;
    g.way = room ? way : GT4_ROLL_NOW;
    g.legacy_go = g.way == GT4_ROLL_FIRST;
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
        g.best[i] = g.file[i] = -100.0f;
    }
    /* GT4's own values for a rolling start: the first car's metres, the speed, the metres between cars */
    S16(conductor, 0xF884) = (short)g.front;
    U8(conductor, 0xF886) = SPEED;
    U8(conductor, 0xF887) = (u8)(g.gap / 2);
    gt4_dbg("rygar: rolling start in two files: %d cars, rows %d m apart from %d m, room %d and %d cm", g.cars, g.gap, g.front, (int)(g.room[0] * 100.0f), (int)(g.room[1] * 100.0f));
}
int gt4_rygar_roll_room(u8 room[2]) /* 0: another start, else the way its files went; the room they had */
{
    int i;
    for (i = 0; g.conductor && i < 2; i++)
        room[i] = (u8)(g.room[i] / ROOM_STEP + 0.5f);
    return g.conductor ? g.way : 0;
}

/* Its place on the grid, 0 first: the metres from the line, and how far beside the racing line. 2: on the road there, however high above
 * the line it is (func_00363B10.cpp) */
int gt4_rygar_roll_place(void *conductor, int car, int place, int *distance, float *beside)
{
    if (!g.conductor || conductor != g.conductor || car < 0 || car >= GT4_GRID_MAX)
        return 0;
    if (g.way >= GT4_ROLL_SURVEYED && !g.points)
        survey();
    g.side[car] = place & 1 ? -1 : 1;
    *distance = g.front - place / 2 * g.gap - (place & 1) * (g.gap / 2);
    *beside = lane(g.side[car], (float)*distance);
    return g.way >= GT4_ROLL_ON_ROAD ? 2 : 1;
}

static int index_of(const char *car) { return U8(car, BODY + 0x440); }
static int ours(const char *car) { return g.conductor && P(car, 4) == g.conductor && index_of(car) < g.cars && g.side[index_of(car)]; }
static int rolling(const char *car) { return U8(car, BODY + 0x467) == 1 && S16(car, BODY + LAP) == 0; }
static int fading(const char *car) { return !gt4_ai_on(P(car, 4)) && S16(car, BODY + LAP) == 1 && U8(car, BODY + 0x466) != 0 && g.fade[index_of(car)] > 0.0f; }
static float progress(const char *car, float length) /* metres from the line, below 0 on the run-up */
{
    return (S16(car, BODY + LAP) - 1) * length + F(car, BODY + 0x4A4);
}
/* A car is still in its file or on its way out of it, where one car's driver looks at the others (func_0034DB30.cpp) */
int gt4_rygar_roll_busy(void)
{
    int i;
    if (!g.conductor || g.over)
        return 0;
    for (i = 0; i < g.cars; i++)
    {
        const char *car = func_0034C190(g.conductor, i);
        if (rolling(car) || fading(car) || (S16(car, BODY + LAP) == 0 && !gt4_ai_on(g.conductor)))
            return 1;
    }
    g.over = 1;
    return 0;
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
    float side;
    if (!ours(car))
        return 0.0f;
    if (!rolling(car) && !fading(car))
        return 0.0f;
    side = lane(g.side[index_of(car)], progress(car, DynamicsConductor__GetCourseLength(g.conductor)));
    return rolling(car) ? side : side * fade(car);
}

/* The computer driver looked at a point of its line, relative to its car (func_00464868): the same point of its file */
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

static int bends(float at) /* the line, from here to where a driver looks */
{
    const int from = (int)ai_clamp((at - g.from) / g.step, 0.0f, (float)(g.points - 1));
    int i;
    for (i = from; i < g.points && i <= from + (int)(4 * AHEAD / SURVEY); i++)
        if (ai_abs(ai_turn(g_road[from].heading, g_road[i].heading)) > 0.1f)
            return 1;
    return 0;
}
static void learn_room(const char *car)
{
    const int me = index_of(car), side = g.side[me];
    const float at = progress(car, DynamicsConductor__GetCourseLength(g.conductor));
    float file = lane(side, at), x, y, z, heading, reached, room;
    int i;
    const char *hold = g_driving;
    for (i = 1; g.points && i <= AHEAD; i++) /* it steers for a point ahead: where the files move over, it does so before */
    {
        const float there = lane(side, at + 4.0f * i);
        if (side * there < side * file)
            file = there;
    }
    g_driving = 0;
    heading = func_004649F0((char *)g.conductor + 0xDA50, LINE, 0, &x, &y, &z, F(car, BODY + 0x4A4));
    g_driving = hold;
    reached = side * ((F(car, BODY) - x) * func_0057D1F0(heading) + (F(car, BODY + 4) - y) * func_0057D2B8(heading));
    /* in its file, or still on its way there (to one that just moved over as well), or it cuts a corner */
    if (side * file - reached <= STUCK || reached > g.best[me] + 0.1f || (g.points && (ai_abs(file - g.file[me]) > 0.2f || bends(at))))
    {
        g.best[me] = reached;
        g.file[me] = file;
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
