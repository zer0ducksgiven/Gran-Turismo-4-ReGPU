/* GT Mode co-op: the cars of a race several copies share (docs/COOP-PLAN.md; the link is src/hal/coop_net.cpp).

   Each copy runs its own player's car as ever, with no delay on it; the starter's also runs the computer's.
   Every step it sends those cars' states, and the rest of its field follows the states the other copies send:
   carried on from when they were true to now, and the car steered there through its speed and turn rate, its
   own physics running all the while (wheels, body, road height). GT4's cut online mode did the same (race
   func_003F12B0, func_003F0A48, func_003F05E0; control state 4 is its network car), for six cars at 60 Hz.

   The starter's numbers, which messages use: the starter's car is 0, then the computer's, then the guests', one
   each. A player is car 0 in their own copy, and the starter's car has their number there. When a player is gone
   the computer drives that car, in the copy of the first player still in the race (the starter's, then the
   first guest's...): which car is whose is the link's to say, gt4_coop_who_runs. */
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef struct CoopCar { /* = Car in src/hal/coop_net.cpp */
    int time;               /* the shared clock, 1/3000 s */
    u8 id, gear, throttle, brake;
    short steer;
    u8 flags, handbrake;    /* flags: 1 in reverse */
    float pos[3], angle, vel[2], angvel, accel[2], angacc;
} CoopCar;

#define F(p, o) (*(float *)((u8 *)(p) + (o)))
#define DT 0x1.111110p-6f
#define STATE(car) ((car)[0x104 + 0x466]) /* 0 the player, 1 the B-spec driver, 2 the computer, 4 followed */
#define FOLLOWED 4
#define COMPUTER 2

extern int gt4_envflag(const char *);
extern void gt4_dbg(const char *, ...);
extern int gt4_coop_race_role(void); /* 0: the race is this player's alone */
extern int gt4_coop_event_open(void);
extern int gt4_coop_now(void);
extern int gt4_coop_alive(void);
extern int gt4_coop_guests(void);       /* the players in the race besides its starter */
extern int gt4_coop_own_id(int cars);   /* this player's car */
extern int gt4_coop_who_runs(unsigned char *flags, int cars, int start); /* a car: 1 this copy runs it, 2 its player drives; returns 1 if no other player drives */
extern void gt4_coop_race_begin(int cars);
extern void gt4_coop_send(const void *cars, int count);
extern int gt4_coop_take(int id, void *out);
extern int gt4_coop_tune(float *stiffness, float *damping);
extern void gt4_coop_result(int place, int winner);
extern int gt4_coop_over(int place, int guess);
extern void gt4_coop_note(int frame, int cars, float mean, float worst, float age);
extern void func_0036BEB8(void *car, int gear);
extern float func_00348800(float);
extern float func_0036CC40(float, float);
extern float func_0057D1F0(float); /* cos */
extern void func_003F1BD8(void *conductor, int event, int car, int spec); /* the race's events: 10 a car's driver changes (0 the player, 1 B-spec) */
extern float func_0057D2B8(float); /* sin */

static struct {
    int on, count, frames, held, heldFrom;
    float clock;                      /* the step's own time, kept to the shared clock (clock + base) */
    int base;
    int have[GT4_GRID_MAX];
    CoopCar last[GT4_GRID_MAX];       /* each followed car's newest state */
    float accel[GT4_GRID_MAX][3];     /* own cars' accelerations, smoothed */
    float sum, worst, age;
    int hard, ram;                    /* test runs: GT4_COOP_HARD (GT4's own contact), GT4_COOP_RAM (below) */
    int won;                          /* the first over the line: 1 + its number if another player drove it, else -1 */
    int own, alone;                   /* this player's number; no other player drives now */
    u8 runs[GT4_GRID_MAX];            /* by number: gt4_coop_who_runs */
    int notes, leans;
    float deepest;
} g;
static float g_k = 100.0f, g_c = 20.0f; /* pull towards the car's place, per second squared and per second */

static u8 *car_at(char *conductor, int i) { return (u8 *)gt4_grid_slot(conductor, 0x6698, 0x10A0, i); }
static int id_of(int i) /* this copy's car i in the starter's numbers, and back */
{
    return i == 0 ? g.own : i == g.own ? 0 : i;
}
static int followed(int i) { return i != 0 && !(g.runs[id_of(i)] & 1); }
static int player(int i) { return i == 0 || g.runs[id_of(i)] & 2; } /* one drives it now */

static int cars_set; /* the shared field's size (gt4_coop_event_field) */
void gt4_coop_cars_set(int cars) { cars_set = cars; }

/* DynamicsConductor__initialize: car i is another player's (who starts as a player does) */
int gt4_coop_player(int i) { return gt4_coop_race_role() && gt4_coop_alive() && i < cars_set && i >= cars_set - gt4_coop_guests(); }

/* a shared race is running: the frame loop (startup func_001016E8) then makes good every step it misses */
int gt4_coop_racing(void) { return g.on && !g.alone; }

/* a car whose speed must not set the computer cars' pace: the computer's, or one that follows */
int gt4_coop_follows(int state) { return g.on && state == FOLLOWED; }

/* DynamicsConductor__initialize, before the cars are placed: the guest stands where the starter's copy has him */
void gt4_coop_places(int *mine, int *theirs)
{
    static int a, b, done;
    int t;
    if (mine == theirs || gt4_coop_race_role() != 2 || !gt4_coop_alive() || gt4_coop_event_open()) /* (an event's field came with its places) */
        return;
    if (done && *mine == a && *theirs == b)
        return; /* the same list again (a restart) */
    t = *mine;
    *mine = a = *theirs;
    *theirs = b = t;
    done = 1;
}

/* and after it. The computer drives a followed car if the other copy goes, so it is set up as the computer's */
void gt4_coop_race_setup(char *conductor, int live)
{
    int i;
    g.on = 0;
    if (!gt4_coop_race_role() || !live)
        return;
    g.count = *(int *)(conductor + 0xF8A0);
    gt4_coop_race_begin(g.count);
    if (!gt4_coop_race_role() || !gt4_coop_alive() || g.count < 2 || !gt4_coop_guests())
        return;
    g.on = 1;
    g.frames = g.held = g.won = g.alone = 0;
    g.own = gt4_coop_own_id(g.count);
    gt4_coop_who_runs(g.runs, g.count, 1);
    g.base = gt4_coop_now();
    g.clock = 0.0f;
    gt4_coop_tune(&g_k, &g_c);
    g.hard = gt4_envflag("GT4_COOP_HARD");
    g.ram = gt4_envflag("GT4_COOP_RAM");
    for (i = 0; i < g.count; i++) {
        g.have[i] = 0;
        g.accel[i][0] = g.accel[i][1] = g.accel[i][2] = 0.0f;
        if (followed(i))
            STATE(car_at(conductor, i)) = FOLLOWED;
    }
    gt4_dbg("co-op: %d cars, %d guests, this player's is number %d", g.count, gt4_coop_guests(), g.own);
}

/* a step was held (a pause): the states known stay as old as they were */
void gt4_coop_held(int held)
{
    int i, d;
    if (!g.on)
        return;
    if (held && !g.held)
        g.heldFrom = gt4_coop_now();
    if (!held && g.held && g.frames) {
        d = gt4_coop_now() - g.heldFrom;
        for (i = 0; i < g.count; i++) { /* (with those that came in during it) */
            if (followed(i) && gt4_coop_take(id_of(i), &g.last[i]))
                g.have[i] = 1;
            g.last[i].time += d;
        }
    }
    g.held = held;
}

static int trophy; /* a first place that is a friend's has not been shown yet */

/* the player finished `place` (0 the first) of a shared race: whether another player won it */
int gt4_coop_friend_won(int place)
{
    int winner;
    trophy = 0;
    if (!gt4_coop_race_role()) return 0;
    winner = gt4_coop_over(place, g.won - 1);
    gt4_dbg("co-op: finished %d%s", place + 1, winner ? ", a friend won: first place for all" : "");
    gt4_coop_result(place, winner);
    trophy = winner != 0;
    return winner != 0;
}

/* the player's place as the scripts see it (func_005C4660): the trophy page, the first to ask after the race, shows
   the place that counts; the results keep the real one */
int gt4_coop_trophy_place(int place)
{
    if (!trophy) return place;
    gt4_dbg("co-op: the trophy page shows the first place, not %d", place + 1);
    trophy = 0;
    return 0;
}

static int step_time(void)
{
    const float now = (float)(gt4_coop_now() - g.base);
    float off;
    g.clock += 50.0f;
    off = now - g.clock;
    if (off > 600.0f || off < -600.0f || !g.frames)
        g.clock = now;
    else
        g.clock += off * 0.0625f;
    return g.base + (int)g.clock;
}

static u8 unit(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 255 : (u8)(int)(x * 255.0f); }

static void pack(const u8 *car, CoopCar *o, float *accel, int time)
{
    const u8 *s = car + 0x104;
    const float to[3] = { F(s, 0x550), F(s, 0x554), F(s, 0x588) };
    int i;
    for (i = 0; i < 3; i++) /* kerbs and bumps make them jump: about 50 ms of smoothing */
        accel[i] += (to[i] - accel[i]) * 0.3f;
    o->accel[0] = accel[0];
    o->accel[1] = accel[1];
    o->angacc = accel[2];
    o->time = time;
    o->gear = s[0x520] & 15;
    o->throttle = unit(F(s, 0x488));
    o->brake = unit(F(s, 0x48C));
    o->handbrake = unit(F(s, 0x490));
    o->steer = (short)(int)(F(s, 0x468) * 8192.0f);
    o->flags = s[0x522] != 0;
    for (i = 0; i < 3; i++)
        o->pos[i] = F(s, i * 4);
    for (i = 0; i < 2; i++)
        o->vel[i] = F(s, 0x544 + i * 4);
    o->angle = F(s, 0x570);
    o->angvel = F(s, 0x57C);
}

/* where the car is now, ticks after its state was true. Beyond a quarter of a second its turning and
   braking are no longer known: from there it runs straight on, and after a second it stops moving. */
static void carry_on(CoopCar *c, int ticks)
{
    float left, dt;
    int n = 0;
    if (ticks < -150) ticks = -150;
    if (ticks > 3000) ticks = 3000;
    left = (float)ticks * 0x1.5d867ap-12f;
    while (left != 0.0f) {
        const float sn = func_0057D2B8(c->angle), cs = func_0057D1F0(c->angle);
        dt = left > DT ? DT : left < -DT ? -DT : left;
        left -= dt;
        if (left < 1e-5f && left > -1e-5f)
            left = 0.0f;
        c->vel[0] += (c->accel[1] * cs - c->accel[0] * sn) * dt;
        c->vel[1] += (c->accel[1] * sn + c->accel[0] * cs) * dt;
        c->angvel += c->angacc * dt;
        c->pos[0] += c->vel[0] * dt;
        c->pos[1] += c->vel[1] * dt;
        c->angle += c->angvel * dt;
        if (++n > 15) {
            c->accel[0] = c->accel[1] = c->angacc = 0.0f;
            c->angvel *= 0.9f;
        } else
            c->angacc *= 0.8f;
    }
}

static void follow(u8 *car, int i, int time)
{
    CoopCar c;
    u8 *s = car + 0x104;
    const int first = gt4_coop_take(id_of(i), &c) ? !g.have[i] : -1;
    float dx, dy, da, off, steer, step;
    int j;
    if (first >= 0) {
        g.last[i] = c;
        g.have[i] = 1;
    }
    if (!g.have[i])
        return;
    c = g.last[i];
    if (time - c.time > 4500) { /* a second and a half of silence: the computer drives until the car is heard of again */
        if (STATE(car) == FOLLOWED)
            gt4_dbg("co-op: nothing heard of car %d, the computer drives it", i);
        STATE(car) = COMPUTER;
        return;
    }
    STATE(car) = FOLLOWED;
    g.age += (float)(time - c.time);
    carry_on(&c, time - c.time);
    if (time - c.time > 3000) /* nothing heard for a second: it waits there */
        c.vel[0] = c.vel[1] = c.angvel = 0.0f;

    F(s, 0x488) = F(s, 0x494) = (float)c.throttle * 0x1.010102p-8f;
    F(s, 0x48C) = (float)c.brake * 0x1.010102p-8f;
    F(s, 0x490) = (float)c.handbrake * 0x1.010102p-8f;
    s[0x522] = c.flags & 1;
    F(s, 0x514) = c.flags & 1 ? 1.0f : 0.0f;
    func_0036BEB8(car, c.gear);
    steer = (float)c.steer * 0x1p-13f;
    step = 0x1.acee9ap-5f;
    off = steer - F(s, 0x468);
    F(s, 0x468) += off > step ? step : off < -step ? -step : off;
    F(s, 0x45C) = func_00348800(F(s, 0x468));

    dx = c.pos[0] - F(s, 0);
    dy = c.pos[1] - F(s, 4);
    da = func_0036CC40(c.angle, F(s, 0x570));
    off = dx * dx + dy * dy;
    off = off > 0.0f ? __builtin_sqrtf(off) : 0.0f;
    g.sum += off;
    if (off > g.worst)
        g.worst = off;
    g.notes++;
    if (first == 1 || off > 12.0f || da > 1.5f || da < -1.5f) { /* too far to drive there: put there */
        for (j = 0; j < (off > 12.0f ? 3 : 2); j++)
            F(s, j * 4) = c.pos[j];
        F(s, 0x544) = c.vel[0];
        F(s, 0x548) = c.vel[1];
        F(s, 0x570) = c.angle;
        F(s, 0x57C) = c.angvel;
        return;
    }
    F(s, 0x544) += (g_k * dx + g_c * (c.vel[0] - F(s, 0x544))) * DT;
    F(s, 0x548) += (g_k * dy + g_c * (c.vel[1] - F(s, 0x548))) * DT;
    F(s, 0x57C) += (g_k * da + g_c * (c.angvel - F(s, 0x57C))) * DT;
}

/* The players' cars. Each copy has the others' where they must be now, give or take what their drivers did
   in the last tenth of a second, so GT4's hard contact would throw both about. The solver (engine
   func_0045BB60) leaves such pairs out, and each copy pushes its own car alone out of the others: softly, they
   lean on each other and may overlap by some centimetres. The other car does the same in its own copy. */
int gt4_coop_soft_pair(int i, int j) { return g.on && !g.hard && i < g.count && j < g.count && player(i) && player(j); }

static void lean(u8 *me, const u8 *other)
{
    u8 *a = me + 0x104;
    const u8 *b = other + 0x104;
    const float *da = *(float **)(me + 0x10), *db = *(float **)(other + 0x10); /* front, rear, width */
    const float ra = da[2] * 0.5f, rb = db[2] * 0.5f;
    float sa, ca, sb, cb, deep = 0.0f, nx = 0.0f, ny = 0.0f, px = 0.0f, py = 0.0f, away, push, turn;
    int i, j;
    const float dx = F(a, 0) - F(b, 0), dy = F(a, 4) - F(b, 4), dz = F(a, 8) - F(b, 8);
    if (dx * dx + dy * dy > 100.0f || dz > 2.0f || dz < -2.0f)
        return;
    sa = func_0057D2B8(F(a, 0x570)), ca = func_0057D1F0(F(a, 0x570));
    sb = func_0057D2B8(F(b, 0x570)), cb = func_0057D1F0(F(b, 0x570));
    for (i = 0; i < 4; i++) { /* each car four discs as wide as it is, nose to tail */
        const float la = (da[0] - ra) + (2.0f * ra - da[0] - da[1]) * (float)i / 3.0f;
        const float ax = -sa * la, ay = ca * la;
        for (j = 0; j < 4; j++) {
            const float lb = (db[0] - rb) + (2.0f * rb - db[0] - db[1]) * (float)j / 3.0f;
            const float x = dx + ax + sb * lb, y = dy + ay - cb * lb, d2 = x * x + y * y;
            float d, in;
            if (d2 >= (ra + rb) * (ra + rb))
                continue;
            d = d2 > 1e-4f ? __builtin_sqrtf(d2) : 0.01f;
            in = ra + rb - d;
            if (in > deep) {
                deep = in;
                nx = x / d, ny = y / d;
                px = ax - nx * ra, py = ay - ny * ra; /* the touching point from this car's middle */
            }
        }
    }
    if (deep <= 0.0f)
        return;
    if (deep > 0.6f)
        deep = 0.6f;
    away = (F(a, 0x544) - F(b, 0x544)) * nx + (F(a, 0x548) - F(b, 0x548)) * ny;
    push = deep * 60.0f - away * 8.0f; /* m/s2: a spring, and half of the closing speed gone in a tenth of a second */
    if (push <= 0.0f)
        return;
    if (push > 40.0f)
        push = 40.0f;
    push *= DT;
    F(a, 0x544) += nx * push;
    F(a, 0x548) += ny * push;
    turn = (px * ny - py * nx) * push * 0.25f;
    F(a, 0x57C) += turn;
    g.leans++;
    if (deep > g.deepest)
        g.deepest = deep;
}

/* race func_0034DB30, once a frame, after the cars' forces and before they move */
void gt4_coop_cars(char *conductor)
{
    CoopCar out[GT4_GRID_MAX];
    int i, n = 0, time;
    if (!g.on)
        return;
    i = g.alone;
    g.alone = gt4_coop_who_runs(g.runs, g.count, 0);
    if (g.alone && !i)
        gt4_dbg("co-op: nobody else drives now");
    for (i = 1; i < g.count; i++) /* a player is gone, and this copy is the one to run the car */
        if (!followed(i) && STATE(car_at(conductor, i)) == FOLLOWED) {
            gt4_dbg("co-op: the computer takes car %d (number %d)", i, id_of(i));
            STATE(car_at(conductor, i)) = COMPUTER;
            g.have[i] = 0;
        }
    if (!g.won) /* (+0x5B6: the car has finished; not when the computer brought a player's car home) */
        for (i = 0; i < g.count && g.won <= 0; i++)
            if (car_at(conductor, i)[0x5B6])
                g.won = i && player(i) && STATE(car_at(conductor, i)) == FOLLOWED ? 1 + id_of(i) : -1;
    if (g.frames == 1200 && gt4_envflag("GT4_TEST_PIT_BSPEC")) { /* a test: B-spec takes over, as the pit menu does it (func_0035BF08) */
        u8 *own = car_at(conductor, 0);
        gt4_dbg("co-op: test: B-spec drives this player's car from now");
        func_003F1BD8(*(void **)(own + 4), 10, own[0x104 + 0x440], 1);
    }
    time = step_time();
    *(int *)(conductor + 0xF8BC) = time; /* where the online mode kept its clock: tools/coop_compare.py reads it */
    for (i = 0; i < g.count; i++)
        if (!followed(i)) {
            pack(car_at(conductor, i), &out[n], g.accel[i], time);
            out[n++].id = (u8)id_of(i);
        }
    if (!g.alone)
        gt4_coop_send(out, n);
    for (i = 0; i < g.count; i++)
        if (followed(i))
            follow(car_at(conductor, i), i, time);
    if (g.ram && g.have[g.count - 1]) { /* test runs: this car is drawn into the other player's */
        u8 *a = car_at(conductor, 0) + 0x104;
        const u8 *b = car_at(conductor, g.count - 1) + 0x104;
        const float x = F(b, 0) - F(a, 0), y = F(b, 4) - F(a, 4), d2 = x * x + y * y;
        if (d2 > 1.0f && d2 < 900.0f && F(a, 0x53C) > 5.0f) {
            const float pull = 4.0f * DT / __builtin_sqrtf(d2);
            F(a, 0x544) += x * pull;
            F(a, 0x548) += y * pull;
        }
    }
    for (i = 1; i < g.count && !g.hard; i++)
        if (followed(i) && player(i) && g.have[i])
            lean(car_at(conductor, 0), car_at(conductor, i));
    if (++g.frames % 300 == 0 && g.notes) {
        gt4_coop_note(g.frames, g.count - n, g.sum / (float)g.notes, g.worst, g.age / (float)g.notes / 3.0f);
        if (g.leans)
            gt4_dbg("co-op: the players' cars touched for %d steps, %d cm deep at most", g.leans, (int)(g.deepest * 100.0f));
        g.leans = 0;
        g.deepest = 0.0f;
        g.sum = g.worst = g.age = 0.0f;
        g.notes = 0;
    }
}

/* the names over the cars (coop_names.c): the race's car i, 0 past the last; *id its number, -1 when no other player
   drives it now */
char *gt4_coop_other(char *conductor, char *own, int i, int *id)
{
    if (!g.on || i >= g.count || !conductor || (char *)car_at(conductor, 0) != own)
        return 0;
    *id = player(i) && followed(i) && STATE(car_at(conductor, i)) == FOLLOWED ? id_of(i) : -1;
    return (char *)car_at(conductor, i);
}
