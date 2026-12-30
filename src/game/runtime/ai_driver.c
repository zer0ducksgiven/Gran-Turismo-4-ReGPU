/* Our computer drivers in the race (include/ai_race.h). How they think is in include/ai_driver.h; here is what they think with: the
 * course's racing line and the road beside it, the cars, what tyres and brakes can do on the ground there is, and the pedals.
 *
 * GT4's own driver (func_00465078) still runs for each car: its steering drives the car to a point of its line, and ours moves that
 * point (as the rolling start's files do, rygar_start.c). The pedals are ours, from GT4's own corner speeds (func_004674F0, which has the
 * event's difficulty in it) for every corner in reach and not only the next. A driver in the pits, on its way back to the road after a
 * crash, or rolling up to the line is GT4's.
 *
 * Everything is worked out from the race itself, once a game frame and in the order of its cars, so that a replay's cars, whose drivers
 * drive again, do the same. */
#include "../include/ai_race.h"
#include "../include/ai_driver.h"
#include "../include/ai_driver_1.h"
#include "../include/ai_driver_2.h"
#include "../include/rygar.h"
#include "../include/rygar_tyres.h"
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef unsigned short u16;
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define S8(p, o) (*(signed char *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define U16(p, o) (*(u16 *)((char *)(p) + (o)))
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define PILOT 0x14 /* GT4's driver in an entrant */
#define BODY 0x104 /* and its car */
#define LINE 6     /* the racing line */

extern char *func_0034C190(void *conductor, int i);
extern short func_0034C750(void *conductor); /* whether the course has a pit lane */
extern float func_0034C780(void *conductor, int i); /* the pit lane's gates (0: line 3 starts, 1: entry check) */
extern float DynamicsConductor__GetCourseLength(void *conductor);
extern char *SPEC_DATABASE__RaceSpec__getRaceLabel(void *spec);
extern const char *func_004472A0(void *spec); /* the course's name */
extern char *CourseData__getRunway(void *data);
extern float func_0057D1F0(float), func_0057D2B8(float); /* cos, sin */
extern float func_004649F0(void *course, int line, int start, float *x, float *y, float *z, float distance);
extern int func_0046BB48(void *course, unsigned line); /* the line there is for it, or -1 */
extern int func_00463C28(void *pilot, int line, int at_once);
extern float func_004674F0(void *pilot, int node);
extern char *func_00463BB8(void *pilot); /* the event's numbers for this driver */
extern u8 *func_00359510(void *data);
extern char *func_00360F80(void *data, int wheel, int surface);
extern float func_00359568(const void *curve, float x);
extern float func_00467470(void *car, int surface);
extern float func_00463988(void *pilot, float from, float to);
extern u8 D_00623E50[], D_00620DE7;
extern char DynamicsConductorSinglePlayer__vtable[], DynamicsConductorFreePractice__vtable[];
extern void gt4_dbg(const char *, ...);
extern int gt4_envint(const char *name);

typedef struct View /* the pieces of a line (func_00469F08) */
{
    u8 mode, stride;
    short unknown;
    int count;
    char *data;
    int more;
} View;
extern void func_00469F08(View *, void *course, int line);
extern char *func_00469FC8(View *, int i);

enum { STATIONS = 6400, PIECES = 256, CONTACTS = 256 };
#define STEP 4.0f
#define AIM_LOST 7.0f /* how far away a car aims that finds its way back */
#define AIM_GAIN 1.3f /* how far beyond its place a car aims that is beside it, a metre for each metre */
#define VERSION 4 /* of the drivers: a replay is driven by the ones it was made with (1: 0.10.7 and 0.10.8, ai_driver_1.h; 2: up to 0.11.3, ai_driver_2.h; 3: up to 0.11.5) */
#define FAULT 0x80 /* a contact's penalty asks whose fault it was */

typedef struct Contact
{
    int frame, a, b;
    float amount, blame, closing, s, da, db, speed;
} Contact;

static struct
{
    char *conductor;
    int drivers; /* their strength in percent; 0: GT4's own */
    int version; /* which drivers: VERSION, or those of a replay from before */
    int fault, frame, cars, pieces;
    AiLine line;
    float speeds[AI_CARS][PIECES];
    float brake[AI_CARS], grip[AI_CARS], tc[AI_CARS], abs[AI_CARS], throttle[AI_CARS], pedal[AI_CARS], free[AI_CARS], need[AI_CARS];
    float push[AI_CARS]; /* what it adds to a corner's speed, m/s, once it has it in hand */
    float stuck_at[AI_CARS]; /* where it last had to back off a wall, */
    float shy[AI_CARS]; /* how far it aims away from that wall since */
    int stuck[AI_CARS], backing[AI_CARS]; /* how often it had to there; it does now */
    float still[AI_CARS];
    int moved[AI_CARS], going; /* it has driven off; frames since the first one did */
    int near[AI_CARS], fresh[AI_CARS], drives[AI_CARS];
    AiSeen seen[AI_CARS];
    AiMind mind[AI_CARS];
    AiPlan plan[AI_CARS];
    float blame[AI_CARS]; /* of the contact just now */
    int shoved[AI_CARS];  /* the frame another's fault last hit it */
    Contact contacts[CONTACTS];
    int contact_count;
} g;
static AiStation g_at[STATIONS];
static AiPiece g_piece[PIECES];
static int g_first[PIECES]; /* the first station of a piece */
static int g_replay;        /* what the replay last loaded was driven with */

static int replaying(char *conductor)
{
    char *base = P(P(conductor, 0), 0x84);
    return base && (unsigned)I(base, 0xCC8) >= 2;
}
static int index_of(const char *car) { return U8(car, BODY + 0x440); }
static int fast(const char *piece) { return U8(piece, 0) == 0 || S8(piece, 2) == -128 || ai_abs(F(piece, 0x18)) < 1; }

int gt4_ai_on(const void *conductor) { return conductor == g.conductor && g.drivers > 0; }

/* The racing line as points STEP metres apart, and the pieces GT4 has it in */
static int survey(char *conductor)
{
    void *course = conductor + 0xDA50;
    const float length = DynamicsConductor__GetCourseLength(conductor);
    View v;
    int i, k, n;
    if (length < 200 || func_0046BB48(course, LINE) != LINE)
        return 0;
    func_00469F08(&v, course, LINE);
    if (v.count < 2 || v.count > PIECES)
        return 0;
    g.pieces = v.count;
    for (i = 0; i < v.count; i++)
    {
        const char *p = func_00469FC8(&v, i);
        const int long_one = v.mode != 0;
        g_piece[i].from = F(p, 0x14);
        g_piece[i].curve = fast(p) ? 0 : 1 / F(p, 0x18);
        g_piece[i].slope = long_one ? func_0057D2B8(F(p, 0x1C)) : 0;
        g_piece[i].late = S8(p, 1) * .01f;
        g_first[i] = -1;
    }
    n = (int)(length / STEP);
    if (n > STATIONS)
        n = STATIONS;
    g.line.at = g_at;
    g.line.count = n;
    g.line.length = length;
    g.line.step = length / n;
    g.line.pit_s = g.line.pit_d = 0;
    g.line.pit_side = 0;
    for (i = 0; i < n; i++)
    {
        AiStation *a = g_at + i;
        const float s = i * g.line.step;
        a->heading = func_004649F0(course, LINE, 0, &a->x, &a->y, &a->z, s);
        for (k = v.count - 1; k > 0 && g_piece[k].from > s; k--)
            ;
        if (k == 0 && g_piece[0].from > s) /* (before the first one's start it is still the last) */
            k = v.count - 1;
        a->node = (u8)k;
        if (g_first[k] < 0)
            g_first[k] = i;
        a->minus = a->plus = 0;
        a->triangle = 0xFFFF;
        a->surface = 0;
    }
    for (i = 0; i < n; i++) /* the bend over 12 metres: the pieces' joints are not all smooth */
        g_at[i].curve = ai_turn(g_at[(i + n - 1) % n].heading, g_at[(i + 2) % n].heading) / (3 * g.line.step);
    gt4_ai_road(CourseData__getRunway(P(P(conductor, 0xCBD8), 4)), g_at, n, g.version >= 3);
    /* where the pit-in line (line 3) leaves the racing line, and on which side */
    if (func_0034C750(conductor) && func_0046BB48(course, 3) == 3)
    {
        const float g0 = ai_wrap(func_0034C780(conductor, 0), length);
        const float g1 = ai_wrap(func_0034C780(conductor, 1), length);
        float span = ai_wrap(g1 - g0, length), px, py, pz, ps, pd0, pd, sum_d = 0;
        if (span < 20.0f || span > length * .5f)
            span = 120.0f;
        func_004649F0(course, 3, 0, &px, &py, &pz, g0);
        ai_locate(&g.line, px, py, pz, ai_station(&g.line, g0), 12, func_0057D1F0, func_0057D2B8, &ps, &pd0);
        for (k = 1; k <= 4; k++)
        {
            const float at = ai_wrap(g0 + span * k * .25f, length);
            func_004649F0(course, 3, 0, &px, &py, &pz, at);
            ai_locate(&g.line, px, py, pz, ai_station(&g.line, at), 16, func_0057D1F0, func_0057D2B8, &ps, &pd);
            sum_d += pd;
        }
        if (ai_abs(sum_d) > 1.0f)
        {
            const AiStation *gs = g_at + ai_station(&g.line, g0);
            const int side = sum_d < 0 ? -1 : 1;
            const float want_d = side < 0 ? ai_min(pd0, -1.5f) : ai_max(pd0, 1.5f);
            g.line.pit_side = side;
            g.line.pit_s = g0;
            g.line.pit_d = ai_clamp(want_d, ai_min(-(gs->minus - 1.3f), 0), ai_max(gs->plus - 1.3f, 0));
        }
    }
    return 1;
}

void gt4_ai_begin(void *conductor)
{
    char *race = P(conductor, 0);
    const char *label = race && P(race, 0x70) ? SPEC_DATABASE__RaceSpec__getRaceLabel(P(race, 0x70)) : 0;
    const int again = replaying(conductor);
    const int ours = P(conductor, 0x10140) == DynamicsConductorSinglePlayer__vtable || P(conductor, 0x10140) == DynamicsConductorFreePractice__vtable;
    const int asked = gt4_envint("GT4_AI_VERSION");
    int i, kept;
    g.conductor = conductor;
    g.frame = g.contact_count = g.going = 0;
    g.line.count = 0;
    g.cars = I(conductor, 0xF8A0);
    if (g.cars > AI_CARS)
        g.cars = AI_CARS;
    kept = !ours ? 0 : again ? g_replay : label ? gt4_ai_drivers(label) << 8 | (asked > 0 && asked < VERSION ? asked : VERSION) | FAULT : 0; /* (the variable is for tests) */
    g.version = kept & 0x7F;
    g.fault = (kept & FAULT) != 0;
    g.drivers = kept & 0x7F ? kept >> 8 : 0;
    if (!again)
        g_replay = kept; /* (the race just driven is shown again from memory) */
    if (ours && P(conductor, 0xCBD8) && !survey(conductor))
        g.line.count = g.drivers = 0;
    for (i = 0; i < AI_CARS; i++)
    {
        g.near[i] = -1;
        g.moved[i] = 0;
        g.still[i] = 0;
        g.fresh[i] = 1;
        g.drives[i] = 0;
        g.tc[i] = g.abs[i] = g.grip[i] = 1;
        g.push[i] = 0;
        g.stuck[i] = g.backing[i] = 0;
        g.stuck_at[i] = g.shy[i] = 0;
        g.brake[i] = 9;
        g.blame[i] = 1;
        g.shoved[i] = -1000;
        g.seen[i].here = 0;
        g.seen[i].pitting = 0;
        ai_forget(g.mind + i, 0, .75f + (i * 37 % 11) * .05f);
    }
    if (g.drivers && g.line.count)
    {
        float least = 99, most = 0, sum = 0;
        for (i = 0; i < g.line.count; i++)
        {
            const float w = g_at[i].minus + g_at[i].plus;
            least = ai_min(least, w), most = ai_max(most, w), sum += w;
        }
        gt4_dbg("ai: ours at %d%%, %d cars; %s: %d points, %d pieces, the road %d to %d dm wide, %d as a rule", g.drivers, g.cars, func_004472A0(P(race, 0x70)), g.line.count,
            g.pieces, (int)(least * 10), (int)(most * 10), (int)(sum * 10 / g.line.count));
        for (i = 0; i < g.cars && gt4_envint("GT4_AI_LOG") > 0; i++) /* the event's numbers for each driver */
        {
            char *car = func_0034C190(conductor, i);
            const char *p = car + PILOT, *q = func_00463BB8((void *)p);
            gt4_dbg("ai: car %d: brakes %d%% of %d%%, corners %d%% of %d%% %+d cm/s, throttle %d%%, push %d cm/s after %d frames, steering %d%%", i, (int)(F(q, 0) * 100), (int)(F(p, 0xBC) * 100), (int)(F(q, 4) * 100),
                (int)(F(p, 0xB8) * 100), (int)(F(q, 8) * 100), (int)(F(q, 0x6C) * 100), (int)(F(q, 0x5C) * 100), I(q, 0x68), (int)(F(q, 0xC) * 100));
        }
    }
}

/* On a line of its own round the course: not in the pits, not on an errand of GT4's */
static int racing(const char *car)
{
    const int line = U8(car, PILOT + 0x1C);
    return S8(car, BODY + 0x466) == 2 && U8(car, BODY + 0x467) == 0 && line != 3 && line != 4;
}

void gt4_ai_look(void *conductor)
{
    int i;
    if (conductor != g.conductor || !g.line.count)
        return;
    g.frame++;
    g.cars = I(conductor, 0xF8A0) > AI_CARS ? AI_CARS : I(conductor, 0xF8A0);
    for (i = 0; i < g.cars; i++)
    {
        const char *car = func_0034C190(conductor, i), *b = car + BODY, *data = P(car, 0x10);
        AiSeen *o = g.seen + i;
        const AiStation *a;
        float c, n, turn, x, y;
        const int guess = ai_station(&g.line, F(b, 0x4A4)), line = U8(car, PILOT + 0x1C);
        g.near[i] = ai_locate(&g.line, F(b, 0), F(b, 4), F(b, 8), guess, 10, func_0057D1F0, func_0057D2B8, &o->s, &o->d);
        a = g_at + g.near[i];
        c = func_0057D1F0(a->heading), n = func_0057D2B8(a->heading);
        o->vs = -F(b, 0x544) * n + F(b, 0x548) * c;
        o->vd = F(b, 0x544) * c + F(b, 0x548) * n;
        turn = F(b, 0x570) - a->heading;
        x = ai_abs(func_0057D1F0(turn)), y = ai_abs(func_0057D2B8(turn));
        o->half = F(data, 8) * .5f * x + (F(data, 0) + F(data, 4)) * .5f * y;
        o->front = F(data, 0) * x + F(data, 8) * .5f * y;
        o->rear = F(data, 4) * x + F(data, 8) * .5f * y;
        o->human = S8(b, 0x466) != 2;
        o->pitting = g.version >= 4 && racing(car) && (U8(b, 0x4B1) & 8) != 0;
        {
            const int in_pit = line == 4 || U8(b, 0x467) == 3 || ((line == 3 || U8(b, 0x467) == 2 || U8(b, 0x467) == 4) && (U8(b, 0x4B1) & 0x10));
            o->here = ai_abs(o->d) < 25 && !((g.version >= 4 ? in_pit : (line == 3 || line == 4 || U8(b, 0x467) == 2)) && ai_abs(o->d) > 5);
        }
        o->want = !o->human && g.drives[i] ? g.mind[i].offset + ai_clamp(g.mind[i].want - g.mind[i].offset, -1.5f, 1.5f) : o->d;
        if (o->vs > 5)
            g.moved[i] = 1;
        if (g.moved[i] && !g.going)
            g.going = g.frame;
        g.still[i] = ai_abs(o->vs) < 4 && (g.moved[i] || g.going && g.frame - g.going > 180) ? g.still[i] + 1 / 60.0f : 0;
        o->still = g.still[i];
        o->progress = (S16(b, 0x4AC) - 1) * g.line.length + F(b, 0x4A4);
    }
}

/* ---- What the ground gives ---- */

static int ground_at(char *car, int station, int kind, float *grip, float *left)
{
    const AiStation *a = g_at + station;
    *grip = 1, *left = -1;
    return a->triangle == 0xFFFF ? kind : gt4_rygar_weather_at(g.conductor, car, a->triangle, a->surface, kind, station / (float)g.line.count, a->x, -a->y, grip, left);
}
int gt4_ai_ground(const char *pilot, int node, int kind, float *grip)
{
    int i, best = kind, step;
    *grip = 1;
    if (!gt4_ai_on(P(pilot, 0xE4)) || U8(pilot, 0x1C) != LINE || node < 0 || node >= g.pieces || g_first[node] < 0)
        return kind;
    for (step = 1, i = g_first[node]; g_at[(i + step) % g.line.count].node == node && step < 60; step++)
        ;
    { /* the worst of five places of the corner */
        float least = 9;
        int k;
        for (k = 0; k < 5; k++)
        {
            float here, left;
            const int s = ground_at(P(pilot, 0xE8), (i + step * k / 5) % g.line.count, kind, &here, &left);
            const float rank = left >= 0 ? left : here * (s == kind ? 1 : s == 5 ? .45f : .8f);
            if (rank < least)
                least = rank, best = s, *grip = here;
        }
    }
    return best;
}

/* The brakes' and the tyres' best there, in m/s2, as GT4 works it out for its own driver (func_00463EA8); *grip: beside a dry road's */
static float brakes(char *car, int station, float *grip)
{
    char *pilot = car + PILOT, *b = car + BODY, *data = P(car, 0x10), *wheels = data + 4, *numbers = func_00463BB8(pilot);
    u8 *axles = func_00359510(data);
    const int dry = g_at[station].surface, slot = axles[0x10] * 4;
    int i, n = 0, kind, pass;
    float k, wear = 0, mu[2], air, skill, a, left;
    kind = ground_at(car, station, dry, &k, &left);
    for (pass = 0; pass < 2; pass++)
    {
        const int on = pass ? dry : kind;
        char *tyre = func_00360F80(data, axles[0xC], on);
        mu[pass] = F(tyre, 8 + on * 4) * func_00467470(car, on) * func_00359568(tyre + 0x1AC, F(data, 0x103C) * .5f / F(wheels, slot + 0x2D0)) * F(tyre, 0x16C) * F(wheels, slot + 0xFF0);
    }
    *grip = ai_clamp(mu[0] * k / ai_max(mu[1], .01f), .2f, 1.2f);
    k *= mu[0] * rygar_tyre_plan(gt4_rygar_tyres_left(car, kind)); /* (snow tyres: rygar_tyres.h) */
    if (!(U8(b, 0x4B1) & 0x10))
    {
        for (i = 0; i < axles[1]; i++)
            if ((signed char)axles[0x3C + i] > 0)
                wear += F(car, 0x1B4 + i * 0xEC), n++;
        if (n)
            k *= wear / n;
    }
    air = 1 + F(numbers, 0x70) * F(b, 0x53C) * F(b, 0x53C) * .6f + F(numbers, 0x74);
    a = 9.75f * k * air;
    if (F(data, 0x101C) > 0)
        a = ai_min(a, 1 / (2 * F(data, 0x101C)));
    skill = F(pilot, 0xBC);
    skill = F(numbers, 0) * (skill + func_00463988(pilot, func_00359568(D_00623E50 + 0xDC, skill), func_00359568(D_00623E50 + 0xE8, skill)));
    return ai_clamp(a * ai_clamp(skill, .8f, 1.15f), 1.2f, 25);
}

/* ---- The drive ---- */

/* 1: the driven wheels spin, or the braked ones stop, more than their tyres like (GT4's own aids do the rest) */
static float slipping(char *car, int braking)
{
    char *data = P(car, 0x10);
    u8 *axles = func_00359510(data);
    float most = 0;
    int i;
    for (i = 0; i < axles[1] && i < 4; i++)
    {
        const char *w = car + 0x164 + i * 0xEC, *tyre;
        const float slip = F(w, 0x38);
        float best;
        if (F(w, 0x48) <= 0 || (braking ? slip <= 0 : slip >= 0))
            continue;
        tyre = func_00360F80(data, i, U8(w, 0x89));
        best = braking ? F(tyre, 0x168) : -F(tyre, 0x164);
        if (best > 0)
            most = ai_max(most, ai_abs(slip) / best);
    }
    return most;
}

/* How good this driver is at a corner, of GT4's own range for the event (0 .. 32767, its word +0x68). GT4 throws dice for every corner; ours
 * have a level of their own and vary a little from lap to lap */
static u16 form(int me, int piece, int lap)
{
    const unsigned h = (unsigned)(me * 7919 + piece * 104729 + lap * 1299709 + 12345) * 2654435761u;
    const int level = 21000 + (me * 5 % 8) * 1100, day = (int)(h >> 16) % 6000 - 3000;
    return (u16)(level + day);
}

void gt4_ai_before(char *car)
{
    char *pilot = car + PILOT, *b = car + BODY;
    const int me = index_of(car);
    const float dt = F(b, 0x448);
    float speed, v, now, ahead;
    AiMind *m;
    int i, n;
    u16 dice;
    if (me >= AI_CARS || !gt4_ai_on(P(car, 4)))
        return;
    m = g.mind + me;
    g.drives[me] = racing(car) && g.seen[me].here;
    if (!g.drives[me])
    {
        ai_forget(m, g.seen[me].d, m->bold);
        g.fresh[me] = 1;
        g.tc[me] = g.abs[me] = 1;
        g.push[me] = 0;
        return;
    }
    if (U8(pilot, 0x1C) != LINE)
        func_00463C28(pilot, LINE, 1);
    F(pilot, 0x2C) = 0; /* no blending of lines, no rival, nobody too near: that is ours to see to */
    S8(pilot, 0x51) = -1;
    F(pilot, 0x58) = F(pilot, 0x5C) = 100;
    /* how fast it can take each piece: all of them at first, then the ones ahead often and the others in turn (their speeds change with
     * the tyres and the weather) */
    n = g_at[g.near[me]].node;
    dice = U16(pilot, 0x68);
    for (i = 0; i < g.pieces; i++)
    {
        U16(pilot, 0x68) = form(me, i, S16(b, 0x4AC) + (i < n));
        if (g.fresh[me] || i == (g.frame + me) % g.pieces || (g.frame + me) % 8 == 0 && (i - n + g.pieces) % g.pieces < 4)
            g.speeds[me][i] = g_piece[i].curve == 0 ? AI_FAST : func_004674F0(pilot, i) * g.drivers * .01f;
    }
    U16(pilot, 0x68) = form(me, 0, 0);
    if (g.fresh[me] || (g.frame + me) % 8 == 0)
    {
        float a, c;
        const int next = ai_station(&g.line, g.seen[me].s + F(b, 0x53C) * 1.5f + 5);
        now = brakes(car, g.near[me], &a);
        ahead = brakes(car, next, &c);
        g.brake[me] = ai_min(now, ahead);
        g.grip[me] = ai_min(a, c);
    }
    U16(pilot, 0x68) = dice;
    g.fresh[me] = 0;
    v = ai_max(F(b, 0x53C), 0);
    g.need[me] = (g.version == 1 ? ai_corners_1 : ai_corners)(g_piece, g.speeds[me], g.pieces, n, g.seen[me].s, g.line.length, v, m->offset, g.brake[me], &speed);
    /* GT4's drivers go a little faster once they have held a corner for a while (its numbers for the event say how much, and when). Ours too,
     * as long as the car stays where it is steered */
    {
        const char *numbers = func_00463BB8(pilot);
        const float wide = ai_abs(g.seen[me].d - m->offset), most = ai_max(F(numbers, 0x5C), speed < AI_FAST ? speed * .04f : 0) * ai_min(g.grip[me], 1);
        const float to_pit = g.seen[me].pitting && g.line.pit_side ? ai_gap(g.seen[me].s, g.line.pit_s, g.line.length) : -1;
        const int pit_soon = to_pit > 0 && to_pit < 380.0f;
        if (speed >= AI_FAST || pit_soon)
            g.push[me] = ai_max(g.push[me] - 4 * dt, 0);
        else if (wide > .9f || (m->beside > 0 && g.version != 1))
            g.push[me] = ai_max(g.push[me] - 6 * dt, m->beside > 0 && g.version != 1 ? 0 : -1.5f);
        else if (v > speed + g.push[me] - 1.5f || g.push[me] < 0)
            g.push[me] = ai_min(g.push[me] + most / (I(numbers, 0x68) / 60.0f + 1) * dt, most);
        if (speed < AI_FAST)
            speed += g.push[me];
    }
    speed = ai_min(speed, F(P(car, 0x10), 0xFD8));
    /* it ended up against a wall and does so again at the same place: slower each time and further from that wall, until it is round */
    {
        const int backing = F(b, 0x53C) < (g.backing[me] ? 0 : -1);
        const float on = g.seen[me].progress - g.stuck_at[me];
        if (backing && !g.backing[me])
        {
            g.stuck[me] = g.stuck[me] && ai_abs(on) < 40 ? g.stuck[me] + 1 : 1;
            if (g.stuck[me] == 1)
                g.stuck_at[me] = g.seen[me].progress, g.shy[me] = 0;
            g.shy[me] = ai_clamp(g.shy[me] + (g.seen[me].d < 0 ? 1.2f : -1.2f), -4, 4);
        }
        else if (g.stuck[me] && (on > 26 || on < -40))
            g.stuck[me] = 0, g.shy[me] = 0;
        g.backing[me] = backing;
        if (g.stuck[me] > 1)
            speed = ai_min(speed, ai_max(7 - 1.5f * g.stuck[me], 3));
    }
    g.free[me] = speed;
    (g.version == 1 ? ai_plan_1 : g.version == 2 ? ai_plan_2 : ai_plan)(&g.line, g.seen, g.cars, me, speed, g.brake[me], ai_min(g.grip[me], 1), dt, m, g.plan + me);
    if (g.version != 1 && g.plan[me].avoiding && m->beside > 0 && g_piece[n].curve != 0 && g.free[me] < AI_FAST)
        g.free[me] *= .97f; /* grip reserve to hold a side-by-side lane cleanly through the turn */
}

void gt4_ai_after(char *car)
{
    char *pilot = car + PILOT, *b = car + BODY, *numbers;
    const int me = index_of(car);
    const float dt = F(b, 0x448);
    float throttle, brake, v, slide;
    int lost;
    gt4_ai_driving(0);
    if (me >= AI_CARS || !gt4_ai_on(P(car, 4)) || !g.drives[me] || U8(b, 0x4BC))
        return;
    lost = U8(pilot, 0x1B) != 0; /* GT4's driver turns the car round or backs it off a wall */
    numbers = func_00463BB8(pilot);
    v = F(b, 0x53C);
    if (v < -.5f || lost && (v < 2 || g.seen[me].vs < 1))
        return;
    ai_pedals(v, g.need[me], g.free[me], g.plan[me].speed, &throttle, &brake);
    throttle *= g.plan[me].easy;
    if (F(numbers, 0x6C) < 1)
        throttle *= F(numbers, 0x6C);
    /* a road with little grip: the pedals are felt for, and a slide is caught off the throttle */
    if (g.grip[me] < .95f && !(g.grip[me] > .55f && gt4_rygar_tyres_left(car, 5) > 1)) /* (with snow tyres only on ice: on snow it costs them more than it saves) */
    {
        const float spin = slipping(car, 0), lock = slipping(car, 1);
        g.tc[me] = ai_clamp(g.tc[me] + (spin > 1 ? -6 * ai_min(spin - 1, 1) : 1.2f) * dt, .12f, 1);
        g.abs[me] = ai_clamp(g.abs[me] + (lock > 1 ? -8 * ai_min(lock - 1, 1) : 2) * dt, .15f, 1);
        throttle = ai_min(throttle, g.tc[me]);
        brake = ai_min(brake, g.abs[me]);
        slide = v > 5 ? ai_abs(F(b, 0x540)) / v : 0;
        throttle *= ai_clamp(1 - (slide - .12f) * 5, .2f, 1);
    }
    else
        g.tc[me] = g.abs[me] = 1;
    if (lost) /* it drives at up to 50 km/h then, whatever the corner and the ground: into the same wall again */
        throttle = ai_min(throttle, F(pilot, 0x34)), brake = ai_max(brake, F(pilot, 0x38));
    F(pilot, 0x34) = throttle;
    F(pilot, 0x38) = brake;
    F(b, 0x488) = throttle; /* (GT4 eases the pedal of a car that holds its speed: ours is eased already) */
    g.throttle[me] = throttle;
    g.pedal[me] = brake;
}

/* What GT4's driver aims at, relative to its car: the same point, beside the line */
void gt4_ai_aim(const char *car, int line, float distance, float *x, float *y)
{
    const int me = index_of(car);
    float heading, aside;
    int station;
    gt4_ai_driving(0);
    if (line != LINE || me >= AI_CARS || !gt4_ai_on(P(car, 4)) || !g.drives[me])
        return;
    gt4_ai_driving(car);
    station = ai_station(&g.line, F(car, BODY + 0x4A4) + distance);
    if (U8(car, PILOT + 0x1B) == 2) /* it finds its way back, aiming 40 m on: in a hairpin that is behind the inner wall */
    {
        void *course = g.conductor + 0xDA50;
        const float from = F(car, BODY + 0x4A4), cx = F(car, BODY), cy = F(car, BODY + 4);
        float on, ax, ay, az;
        for (on = 4; on < distance; on += 2)
        {
            func_004649F0(course, LINE, 0, &ax, &ay, &az, ai_wrap(from + on, g.line.length));
            if ((ax - cx) * (ax - cx) + (ay - cy) * (ay - cy) < AIM_LOST * AIM_LOST) /* (inside a bend the line's metres are short) */
                continue;
            *x = ax - cx;
            *y = ay - cy;
            station = ai_station(&g.line, from + on);
            break;
        }
    }
    heading = g_at[station].heading;
    if (g.version == 1)
        aside = g.mind[me].offset;
    else
    {
        const float v = ai_max(F(car, BODY + 0x53C), 5.0f);
        const float lead = ai_clamp(distance / v * .55f, .15f, .40f);
        const float rem = g.mind[me].want - g.mind[me].offset;
        float delta = g.mind[me].rate * lead;
        if (delta * rem > 0)
            delta = ai_abs(delta) > ai_abs(rem) ? rem : delta;
        else
            delta = 0;
        if (g.version == 2 && g.plan[me].avoiding)
        {
            const float lag = g.mind[me].offset - g.seen[me].d;
            if (lag * rem >= 0)
                delta += ai_clamp(lag * .55f, -1.2f, 1.2f);
        }
        aside = g.mind[me].offset + delta;
        {
            const AiStation *a = g_at + station;
            const float half = g.seen[me].half + AI_EDGE;
            aside = ai_clamp(aside, ai_min(half - a->minus, g.mind[me].offset), ai_max(a->plus - half, g.mind[me].offset));
        }
        if (g.version >= 3) /* the car comes after what it aims at, and cuts a bend: as far as it is beside its place it aims to the other side; and in from the road's edge */
        {
            const float soon = g.seen[me].d + g.seen[me].vd * .25f, grip = ai_min(g.grip[me], 1);
            const float beyond = gt4_rygar_tyres_left(car, 5) > 1 && g.grip[me] < .95f ? 0 : AIM_GAIN * grip; /* (a snow tyre in the snow lets go sideways when it is asked for more) */
            aside += ai_clamp((g.mind[me].offset + g.mind[me].rate * .25f - soon) * beyond, -2, 2) - ai_clamp(ai_over(&g.line, g.seen[me].s + v * .25f, g.seen[me].half + .05f, soon), -1.5f, 1.5f);
        }
    }
    if (g.shy[me] != 0 && F(car, BODY + 0x53C) > -1)
    {
        const AiStation *a = g_at + station;
        const float half = g.seen[me].half + AI_EDGE;
        aside = ai_clamp(aside + g.shy[me], ai_min(half - a->minus, 0), ai_max(a->plus - half, 0));
    }
    *x += aside * func_0057D1F0(heading);
    *y += aside * func_0057D2B8(heading);
}
void gt4_ai_point(int line, float distance, float heading, float *x, float *y)
{
    const char *car = line == LINE ? gt4_ai_driving_now() : 0;
    if (!car || F(car, BODY + 0x4A4) != distance)
        return;
    *x += g.mind[index_of(car)].offset * func_0057D1F0(heading);
    *y += g.mind[index_of(car)].offset * func_0057D2B8(heading);
}
int gt4_ai_line(const char *car, int line)
{
    if (index_of(car) >= AI_CARS || !gt4_ai_on(P(car, 4)) || S8(car, BODY + 0x466) != 2 || line == 3 || line == 4)
        return line;
    return LINE;
}

/* ---- Contacts ---- */

void gt4_ai_contact(char *a, char *b, float nx, float ny, float ax, float ay, float bx, float by, float amount)
{
    const int i = index_of(a), k = index_of(b);
    const float size = ai_root(nx * nx + ny * ny);
    const AiStation *at;
    float tx, ty, ahead, blame;
    Contact *c = 0;
    int j;
    if (i >= AI_CARS || k >= AI_CARS || P(a, 4) != g.conductor || !g.line.count || size < 1e-9f)
        return;
    nx /= size, ny /= size;
    at = g_at + (g.near[i] < 0 ? 0 : g.near[i]);
    tx = -func_0057D2B8(at->heading), ty = func_0057D1F0(at->heading);
    ahead = ai_gap(g.seen[k].s, g.seen[i].s, g.line.length);
    blame = ai_blame(nx, ny, tx, ty, ax, ay, bx, by, ahead, (g.seen[i].front + g.seen[i].rear + g.seen[k].front + g.seen[k].rear) * .5f);
    g.blame[i] = blame;
    g.blame[k] = 1 - blame;
    if (amount > .04f && blame < .35f)
        g.shoved[i] = g.frame;
    if (amount > .04f && blame > .65f)
        g.shoved[k] = g.frame;
    /* the log: one line a scuffle */
    for (j = g.contact_count - 1; j >= 0 && j >= g.contact_count - 24; j--)
        if (g.frame - g.contacts[j % CONTACTS].frame < 45 && (g.contacts[j % CONTACTS].a == i && g.contacts[j % CONTACTS].b == k || g.contacts[j % CONTACTS].a == k && g.contacts[j % CONTACTS].b == i))
        {
            c = g.contacts + j % CONTACTS;
            break;
        }
    if (c && c->amount >= amount)
    {
        c->frame = g.frame;
        return;
    }
    if (!c)
        c = g.contacts + g.contact_count++ % CONTACTS;
    c->frame = g.frame;
    c->a = i, c->b = k;
    c->amount = amount;
    c->blame = blame;
    c->closing = (bx - ax) * nx + (by - ay) * ny;
    c->s = g.seen[i].s;
    c->da = g.seen[i].d, c->db = g.seen[k].d;
    c->speed = g.seen[i].vs;
}
int gt4_ai_blameless(const char *car)
{
    return P(car, 4) == g.conductor && g.fault && g.line.count && index_of(car) < AI_CARS && g.blame[index_of(car)] <= .5f;
}
int gt4_ai_shoved(const char *car)
{
    return P(car, 4) == g.conductor && g.fault && g.line.count && index_of(car) < AI_CARS && g.frame - g.shoved[index_of(car)] < 120;
}

/* ---- Its replay, and the automation ---- */

int gt4_ai_replay_load(int kept)
{
    g_replay = (kept & 0x7F) <= VERSION ? kept : 0;
    return g_replay;
}
int gt4_ai_replay_save(void) { return g_replay; }

int gt4_ai_state(int what)
{
    const int i = what & 0xFF;
    switch (what >> 8)
    {
    case 0: return i == 0 ? g.drivers : i == 1 ? g.contact_count : i == 2 ? g.line.count : i == 3 ? g.pieces : g.frame;
    case 1: return (int)(g.seen[i].s * 100);
    case 2: return (int)(g.seen[i].d * 100);
    case 3: return (int)(g.mind[i].offset * 100);
    case 4: return (int)(g.mind[i].want * 100);
    case 5: return (int)(ai_min(g.free[i], AI_FAST) * 100);
    case 6: return (int)(ai_min(g.plan[i].speed, AI_FAST) * 100);
    case 7: return (int)(ai_min(g.need[i], 9) * 100);
    case 8: return (int)(g.brake[i] * 100);
    case 9: return (int)(g.grip[i] * 100);
    case 10: return g.drives[i];
    case 11: return g.mind[i].rival;
    case 12: return (int)(g.mind[i].held * 100);
    }
    return 0;
}
int gt4_ai_line_state(int i, int what) /* a point of the line, in centimetres */
{
    const AiStation *a = g_at + (i < 0 || i >= STATIONS ? 0 : i);
    switch (what)
    {
    case 0: return (int)(a->x * 100);
    case 1: return (int)(a->y * -100); /* (as the world has it) */
    case 2: return (int)(a->z * 100);
    case 3: return (int)(a->minus * 100);
    case 4: return (int)(a->plus * 100);
    case 5: return (int)(a->curve * 1e6f);
    case 6: return a->surface;
    case 7: return a->node;
    case 8: return a->triangle;
    }
    return 0;
}
int gt4_ai_contact_state(int i, int what)
{
    const Contact *c = g.contacts + (i & (CONTACTS - 1));
    switch (what)
    {
    case 0: return c->frame;
    case 1: return c->a;
    case 2: return c->b;
    case 3: return (int)(c->amount * 10000);
    case 4: return (int)(c->blame * 100);
    case 5: return (int)(c->closing * 100);
    case 6: return (int)(c->s * 100);
    case 7: return (int)(c->da * 100);
    case 8: return (int)(c->db * 100);
    case 9: return (int)(c->speed * 100);
    }
    return 0;
}
