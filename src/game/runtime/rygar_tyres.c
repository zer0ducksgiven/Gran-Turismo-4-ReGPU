/* Snow tyres in a race (include/rygar_tyres.h): their grip beside other tyres, the pit stops that change to them and back, and our
 * computer drivers' choice of them.
 *
 * GT4 lets a car change its tyres within the group it started on (normal and sports, or racing) and keeps the parts of that group from
 * the start on (func_0035C4D8). Here every kind has its part, so that a stop can go to snow tyres and back. A change is part of what
 * a replay keeps of the player's hands; the computer's drivers choose again in a replay, from the race alone, and so choose the same.
 *
 * A driver judges the road by what the car's own wheels have run on: the white part of the last lap, and how much more or less that was
 * than in the lap before. It is no better informed than the player. */
#include "../include/ai_race.h"
#include "../include/grid_ext.h"
#include "../include/rygar.h"
#include "../include/rygar_tyres.h"

typedef unsigned char u8;
typedef unsigned short u16;
#define U8(p, o) (*(u8 *)((char *)(p) + (o)))
#define S8(p, o) (*(signed char *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define U16(p, o) (*(u16 *)((char *)(p) + (o)))
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define F(p, o) (*(float *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))
#define BODY 0x104
#define FITTED(c, i) ((u8 *)gt4_grid_slot((c), 0xFB20, 2, (i))) /* the kinds on its axles */
#define BSPEC(c, i) ((u8 *)gt4_grid_slot((c), 0xDA20, 8, (i)))

extern char *func_0034C190(void *conductor, int i);
extern float DynamicsConductor__GetCourseLength(void *conductor);
extern int DynamicsConductor__getCourseType(void *conductor);
extern int func_00343C20(void *car); /* 0: it races */
extern u8 *func_00359510(void *data);
extern void func_004441B8(void *to, const void *equipment); /* a copy */
extern void func_004468F8(void *equipment, long long part);
extern void func_003F3B68(void *to, void *equipment, int, int course_type, int, void *);
extern void func_00361570(void *data, void *from, int axles, int);
extern void func_00361798(void *data, int axles, int);
extern void func_00362E58(void *car, int wheel); /* new tyres on a wheel */
extern void SPEC_DATABASE__CarEquipments__setVariationOrder(void *equipment, int);
extern long long func_0044A048(void *parts, long long table, int stage);
extern void SPEC_DATABASE__DatabaseStorage__getRow(void *, long long key, void *to);
extern char D_006235A8[];
extern u8 D_0069F6C0[];
extern void gt4_dbg(const char *, ...);
extern int gt4_envint(const char *name);

enum { CARS = GT4_GRID_MAX, SAMPLE = 10 /* frames */ };
#define STOP_S 32.0f /* what a stop costs: 12 s of work, and the lane */

typedef struct Driver
{
    int lap, seen, white, frames; /* the lap it is in, the wheels looked at in it and those on snow, its frames */
    float share, before, lap_s;   /* the lap before this one, the one before that (-1: none), and how long it took */
    int asked;                    /* the lap it last thought about a stop */
    int dry, want;                /* its tyres for a dry road; what it comes in for, -1 nothing */
} Driver;
static struct
{
    char *conductor;
    int on;      /* our drivers change to snow tyres and back */
    int started; /* they have chosen their first */
    int best;    /* the race's best tyres for tarmac: an event can ask for normal or sports tyres */
    int fitted;  /* cars that got others on the grid */
    long long part[CARS][2][RYGAR_TYRE_KINDS];
    Driver driver[CARS];
} t;
static int g_replay; /* what the replay last loaded was driven with */

static int replaying(char *conductor)
{
    char *base = P(P(conductor, 0), 0x84);
    return base && (unsigned)I(base, 0xCC8) >= 2;
}
static int tarmac(void *conductor)
{
    const int type = DynamicsConductor__getCourseType(conductor);
    return type != 2 && type != 3;
}

/* ---- What a car may change to ---- */

/* The tyres an event asks for (the RACE row's; MRaceData__getNeedTire): 1 normal, 2 up to sports */
static int best_allowed(char *race)
{
    unsigned char row[256] __attribute__((aligned(8)));
    const long long key = race && P(race, 0x70) ? *(long long *)(P(race, 0x70) + 0x98) : -1;
    if (key == -1)
        return RYGAR_TYRE_ROAD;
    row[0x4A] = 0;
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, key, row);
    return row[0x4A] == 1 ? 2 : row[0x4A] == 2 ? 5 : RYGAR_TYRE_ROAD;
}

void gt4_rygar_tyres_race(void *conductor)
{
    int i, axle, kind;
    t.conductor = conductor;
    if (!replaying(conductor))
        g_replay = gt4_rygar_feature("snow_tyres");
    t.on = g_replay;
    t.started = t.fitted = 0;
    t.best = best_allowed(P(conductor, 0));
    for (i = 0; i < CARS; i++)
    {
        Driver *d = t.driver + i;
        d->lap = d->seen = d->white = d->frames = d->asked = 0;
        d->share = d->before = -1, d->lap_s = 0;
        d->want = d->dry = -1;
        for (axle = 0; axle < 2; axle++)
            for (kind = 0; kind < RYGAR_TYRE_KINDS; kind++)
                t.part[i][axle][kind] = -1;
    }
}
void gt4_rygar_tyres_part(int car, int axle, int kind, long long part)
{
    if (car < 0 || car >= CARS)
        return;
    if (part == -1 && kind == RYGAR_TYRE_SNOW) /* (a replay is played as it was driven with the feature off, too) */
    {
        const unsigned row = gt4_rygar_snow_tyre(25 + axle, 0);
        if (row)
            part = (long long)(25 + axle) << 32 | row;
    }
    t.part[car][axle][kind] = part;
}

/* From the tyres of the start (began) to these: only to snow tyres, or from them to any the event allows */
static int offered(int began, int kind)
{
    return kind == RYGAR_TYRE_SNOW ? began <= RYGAR_TYRE_ROAD : began == RYGAR_TYRE_SNOW && kind <= t.best;
}
static int began_on(void *conductor, int car, int axle) { return ((u8 *)gt4_grid_slot(conductor, 0xF928, 4, car))[axle * 2]; }

long long gt4_rygar_tyres_change(void *conductor, int car, int axle, int kind)
{
    if (conductor != t.conductor || car < 0 || car >= CARS || kind < 0 || kind >= RYGAR_TYRE_KINDS || !tarmac(conductor) || !g_replay
        || !offered(began_on(conductor, car, axle), kind))
        return -1;
    return t.part[car][axle][kind];
}

/* The pit menu's list: for each axle the kinds as bits at +0x40 and their number at +0x3C. What isn't in the garage is taken out after
 * this, as GT4 does it (func_004078D0) */
void gt4_rygar_tyres_menu(void *list, const void *parts, int front, int rear)
{
    int axle, kind;
    if (!gt4_rygar_feature("snow_tyres"))
        return;
    for (axle = 0; axle < 2; axle++)
    {
        char *of = (char *)list + 8 + axle * 0x4C;
        for (kind = 0; kind < RYGAR_TYRE_KINDS; kind++)
            if (offered(axle ? rear : front, kind) && !(I(of, 0x40) & 1 << kind) && func_0044A048((void *)parts, 25 + axle, kind) != -1)
                I(of, 0x40) |= 1 << kind, I(of, 0x3C)++;
    }
}

/* ---- What they hold ---- */

static int index_of(const void *car) { return U8(car, BODY + 0x440); }

void gt4_rygar_tyres_grip(void *car, int wheels)
{
    const u8 *fitted;
    const signed char *side;
    int i;
    if (P(car, 4) != t.conductor)
        return;
    fitted = FITTED(P(car, 4), index_of(car));
    if (fitted[0] != RYGAR_TYRE_SNOW && fitted[1] != RYGAR_TYRE_SNOW || !tarmac(P(car, 4)))
        return;
    side = (const signed char *)func_00359510(P(car, 0x10)) + 0x3C; /* above 0: a front wheel */
    for (i = 0; i < wheels && i < 4; i++)
    {
        char *w = (char *)car + 0x164 + i * 0xEC;
        const float k = rygar_tyre_hold(fitted[side[i] > 0 ? 0 : 1], U8(w, 0x89));
        F(w, 0x54) *= k; /* along */
        F(w, 0x58) *= k; /* and across */
    }
}
float gt4_rygar_tyres_left(const void *car, int surface)
{
    const u8 *fitted;
    float a, b;
    if (!car || P(car, 4) != t.conductor)
        return 1;
    fitted = FITTED(P(car, 4), index_of(car));
    if (fitted[0] != RYGAR_TYRE_SNOW && fitted[1] != RYGAR_TYRE_SNOW || !tarmac(P(car, 4)))
        return 1;
    a = rygar_tyre_hold(fitted[0], surface), b = rygar_tyre_hold(fitted[1], surface);
    return a < b ? a : b;
}

/* ---- Our computer drivers ---- */

/* Other tyres at once, as a stop has them done (func_0035C0B8): on the grid */
static void fit(char *conductor, char *car, int kind)
{
    char numbers[0x600] __attribute__((aligned(16))), equipment[0x180] __attribute__((aligned(16)));
    const int i = index_of(car), wheels = func_00359510(P(car, 0x10))[1];
    int axle, w;
    if (i >= CARS || t.part[i][0][kind] == -1 || t.part[i][1][kind] == -1)
        return;
    func_004441B8(equipment, P(P(P(P(car, 0), 0x60), 8), i * 4) + 0x20);
    for (axle = 0; axle < 2; axle++)
    {
        func_004468F8(equipment, t.part[i][axle][kind]);
        BSPEC(conductor, i)[axle] = FITTED(conductor, i)[axle] = (u8)kind;
    }
    func_003F3B68(numbers, equipment, 0, DynamicsConductor__getCourseType(conductor), 0, D_0069F6C0);
    func_00361570(P(car, 0x10), numbers, 3, 0);
    SPEC_DATABASE__CarEquipments__setVariationOrder(equipment, 2);
    func_00361798(P(car, 0x10), 3, 0);
    for (w = 0; w < wheels; w++)
        func_00362E58(car, w);
    t.fitted++;
}

typedef struct VEntry { short delta, index; int (*fn)(void *); } VEntry;
static int ask(char *conductor, int slot)
{
    const VEntry *e = (const VEntry *)(P(conductor, 0x10140) + slot);
    return e->fn(conductor + e->delta);
}
/* The laps after the one it is in; a race without a number of them goes on for as long as it looks ahead */
static int laps_left(char *conductor, const char *car)
{
    const int laps = ask(conductor, 0x128);
    return laps > 0 && laps < 1000 ? laps - S16(car, BODY + 0x4AC) : RYGAR_TYRE_AHEAD;
}
/* Every driver has a price of its own for a stop: they don't all come in on the same lap */
static float price(int i) { return STOP_S * (.85f + .1f * (i * 5 % 7)); }
static int other(const Driver *d, int now) { return now == RYGAR_TYRE_SNOW ? d->dry : RYGAR_TYRE_SNOW; }

/* On the grid: by what all the cars stand on. asked: the tests' tyres instead, for every car this kind, or from 100 on for each another */
static void first_tyres(char *conductor, int cars, int asked)
{
    int i, w, white = 0, seen = 0;
    for (i = 0; i < cars; i++)
    {
        const char *car = func_0034C190(conductor, i);
        for (w = 0; w < 4; w++)
            white += U8(car, 0x164 + w * 0xEC + 0x89) == 5, seen++;
    }
    for (i = 0; i < cars; i++)
    {
        char *car = func_0034C190(conductor, i);
        const int kind = FITTED(conductor, i)[0];
        t.driver[i].dry = kind <= RYGAR_TYRE_ROAD ? kind : -1;
        if (asked >= 0)
        {
            fit(conductor, car, asked < 100 ? asked : (asked + i - 100) % RYGAR_TYRE_KINDS);
            continue;
        }
        if (!gt4_ai_on(conductor) || S8(car, BODY + 0x466) != 2 || kind > RYGAR_TYRE_ROAD || !seen)
            continue;
        if (rygar_tyres_win(kind, RYGAR_TYRE_SNOW, white / (float)seen, 0, laps_left(conductor, car) + 1, 100) > 0)
            fit(conductor, car, RYGAR_TYRE_SNOW);
    }
    gt4_dbg("tyres: %d of %d wheels on the grid are on snow, %d cars got other tyres", white, seen, t.fitted);
}

/* What a lap was like, and at two thirds of the next whether a stop would pay */
static void think(char *conductor, char *car, int i)
{
    Driver *d = t.driver + i;
    char *b = car + BODY;
    const int lap = S16(b, 0x4AC), now = FITTED(conductor, i)[0];
    const float part = F(b, 0x4A4) / DynamicsConductor__GetCourseLength(conductor);
    float share, win;
    int w, to;
    if (lap != d->lap)
    {
        if (d->lap >= 1 && lap == d->lap + 1 && d->seen > 40)
            d->before = d->share, d->share = d->white / (float)d->seen, d->lap_s = d->frames / 60.0f;
        d->lap = lap, d->seen = d->white = d->frames = 0;
    }
    d->frames++;
    if (d->frames % SAMPLE == 0)
        for (w = 0; w < 4; w++)
            d->white += U8(car, 0x164 + w * 0xEC + 0x89) == 5, d->seen++;
    if ((U16(b, 0x4B8) & 0xC0) == 0xC0 && U16(b, 0x4BA) > 0x285) /* it is being served: the tyres are not on yet */
    {
        share = d->seen > 40 ? d->white / (float)d->seen : d->share;
        to = other(d, now);
        if (d->want < 0 && share >= 0 && to >= 0 && rygar_tyres_win(now, to, share, d->share >= 0 ? share - d->share : 0, laps_left(conductor, car) + 1, 100) > 0)
            d->want = to; /* (here for fuel or worn tyres: then for the better ones) */
        if (d->want >= 0 && d->want != now && U8(b, 0x64E) >= 0xFE)
        {
            U8(b, 0x64E) = U8(b, 0x64F) = (u8)d->want;
            gt4_dbg("tyres: car %d changes from %d to %d in lap %d", i, now, d->want, lap);
        }
        return;
    }
    if (d->want == now)
        d->want = -1;
    if (d->asked == lap || part < .6f + .02f * (i * 3 % 8) || part > .8f || d->seen <= 40)
        return;
    d->asked = lap;
    to = other(d, now);
    if (to < 0 || U8(b, 0x4B1) & 8 || U8(b, 0x4B2) || U8(b, 0x467) || func_00343C20(car) || !ask(conductor, 0x180))
        return;
    share = d->white / (float)d->seen;
    win = rygar_tyres_win(now, to, share, d->share >= 0 ? share - d->share : 0, laps_left(conductor, car), d->lap_s > 20 ? d->lap_s : DynamicsConductor__GetCourseLength(conductor) / 38);
    if (win <= price(i))
        return;
    gt4_dbg("tyres: car %d comes in in lap %d, %d%% of it white, to win %d s", i, lap, (int)(share * 100), (int)win);
    d->want = to;
    U8(b, 0x4B1) |= 4 | 8; /* as for worn tyres (func_00353218) */
}

void gt4_rygar_tyres_frame(void *conductor)
{
    int i, cars;
    if (conductor != t.conductor || !t.on || !tarmac(conductor))
        return;
    cars = I(conductor, 0xF8A0) > CARS ? CARS : I(conductor, 0xF8A0);
    if (!t.started)
    {
        t.started = 1;
        first_tyres(conductor, cars, gt4_envint("GT4_RYGAR_TYRES"));
    }
    if (!gt4_ai_on(conductor))
        return;
    for (i = 0; i < cars; i++)
    {
        char *car = func_0034C190(conductor, i);
        if (S8(car, BODY + 0x466) == 2 && t.driver[i].dry >= 0)
            think(conductor, car, i);
    }
}

/* ---- Its replay ---- */

int gt4_rygar_tyres_replay_save(void) { return g_replay; }
void gt4_rygar_tyres_replay_load(int kept) { g_replay = kept; }
