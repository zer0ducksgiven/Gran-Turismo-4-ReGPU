/* Car damage, capture stage (src/game/include/damage.h). */
#include "../include/damage.h"

extern int gt4_coop_full_damage(void); /* hal/coop_net.cpp: 0 in a race shared with one who has it off */
extern int gt4_damage_host(void); /* src/hal/game.cpp: GT4_DAMAGE / GT4_DAMAGE_LOG */
extern void gt4_dbg(const char *, ...);
extern int gt4_damage_param_host(int which);
extern void gt4_impact_fx(float amount); /* src/hal/chase_camera.cpp + iop_pad.cpp */
extern void func_003C24A8(void *mgr, float *pos, float *vel, float *ground, int count); /* ParticleManager: SparkParticle; ground = the plane they bounce on, a b c d */
extern void func_00395930(void *course, float *pos, int *id, int *kind, float *plane); /* the road under a point; id < 0 = none */
extern float func_0057D1F0(float);
extern float func_0057D2B8(float);
static void *g_particles;
static float g_speed[GT4_GRID_MAX];
static float g_state[GT4_GRID_MAX][5];
void gt4_damage_car_state(int car, float *o)
{
    int k;
    for (k = 0; k < 5; k++)
        o[k] = car >= 0 && car < GT4_GRID_MAX ? g_state[car][k] : 0.0f;
}
float gt4_damage_speed(int car)
{
    return car >= 0 && car < GT4_GRID_MAX ? g_speed[car] : 0.0f;
}
static float g_wall_amount;
float gt4_damage_wall_amount(void)
{
    return g_wall_amount;
}

#define CRUSH_PER_AMOUNT 0.12f /* first log (2026-12-21): a normal wall hit reads ~2, so 1.0 crushed a zone by 0.35 pinned it in 3 hits */
#define MIN_AMOUNT 0.02f      /* resting contact reads ~0.006 per tick, 57 of them in 0.1 s: not a hit */
#define MAX_AMOUNT 4.0f        /* the game's own impulse reached 8514 in a glitched pile-up */
#define MERGE_DIST2 0.09f      /* contacts closer than 0.3 m share a dent */

static gt4_damage_car g_car[GT4_GRID_MAX];
static unsigned g_dumped;
static int g_sel = -1;

void gt4_damage_set_sel(int car)
{
    g_sel = car;
}

int gt4_damage_sel(void)
{
    return g_sel;
}

/* 1: this race's damage acts on driving. Set as each race starts (gt4_damage_begin) and kept in its replay's header, so a
   replay runs as its race did whatever the option says now (func_0034DB30.cpp). */
int gt4port_damage_full;

/* a race starts: mayFull, it is a kind where damage may act on driving; a replay has set gt4port_damage_full from its header */
void gt4_damage_begin(int replay, int mayFull)
{
    if (!replay)
        gt4port_damage_full = mayFull && (gt4_damage_host() & 1) && (gt4_damage_host() & 512) && gt4_coop_full_damage();
    gt4_dbg("damage: %s%s", gt4port_damage_full ? "acts on driving" : (gt4_damage_host() & 1) ? "visual only" : "off", replay ? " (a replay, as its race)" : "");
}

int gt4_damage_on(void)
{
    static int on = -1;
    if (on < 0)
        on = (gt4_damage_host() & 1) != 0;
    return on || gt4port_damage_full;
}

static int logging(void)
{
    return (gt4_damage_host() & 2) != 0;
}

void gt4_dmg_model_reset(void);
extern void gt4_scratch_reset(void);
void gt4_damage_reset(void)
{
    g_dumped = 0;
    gt4_dmg_model_reset();
    gt4_scratch_reset();
    char *p = (char *)g_car;
    unsigned i;
    for (i = 0; i < sizeof g_car; i++)
        p[i] = 0;
}

const gt4_damage_car *gt4_damage_get(int car)
{
    return car >= 0 && car < GT4_GRID_MAX ? &g_car[car] : 0;
}

void gt4_damage_hit(int car, int zone, float amount, float cx, float cy, float px, float py)
{
    gt4_damage_car *c;
    if (!gt4_damage_on() || car < 0 || car >= GT4_GRID_MAX || zone < 0 || zone >= GT4_DMG_ZONES || !(amount > 0.0f))
        return;
    if (amount < MIN_AMOUNT)
        return;
    if (amount > MAX_AMOUNT)
        amount = MAX_AMOUNT;
    amount *= (float)gt4_damage_param_host(3) * 0.01f; /* GT4_DAMAGE_SCALE (percent, default 150): damage comes more easily at low speed too */
    c = &g_car[car];
    c->pend[zone] += amount;
    if (c->npending < 8) {
        gt4_dent *d = &c->pending[c->npending++];
        d->x = cx;
        d->y = cy;
        d->px = px;
        d->py = py;
        d->amount = amount;
        d->zone = zone;
    }
}

/* Scratches (src/host/scratches.h). A car leaning on a wall touches it at a corner, but its whole side drags along it: the longer
   it slides and the flatter it lies against it, the further along the car they reach from there, away from where it is going */
extern void gt4_scratch_reset(void);
extern void gt4_scratch_heal(int car, const float *keep);
extern void gt4_scratch_rub(int car, int by, int face, const float *at);
extern int gt4port_phys_div;
static struct { float slid; unsigned frame; } g_slide[GT4_GRID_MAX][4];
static unsigned g_frame;
void gt4_damage_slide(int car, int other, float amount, float cx, float cy, float px, float py, float vx, float vy)
{
    static float at[6];
    float ax = px < 0 ? -px : px, ay = py < 0 ? -py : py, along, v, half, flat, press, ds, reach;
    int face, fresh;
    unsigned gap;
    if (!gt4_damage_on() || car < 0 || car >= GT4_GRID_MAX || !(ax + ay > 0.5f) || !(amount > 0.0003f)) /* (less: the solver settling, any way round) */
        return;
    if (ax >= ay) { /* a side: pushed to the right, it is the left one */
        face = px > 0 ? 0 : 1;
        half = 2.0f;
        along = cy;
        v = vy;
        flat = (ax - 0.84f) / 0.14f;
    } else {
        face = py > 0 ? 2 : 3;
        half = 0.9f;
        along = cx;
        v = vx;
        flat = 0.0f;
    }
    if (cx == 0.0f && cy == 0.0f) /* (the contact not known: at the end that leads) */
        along = ax >= ay ? (v > 0 ? 1.6f : -1.6f) : (px > 0 ? -0.7f : 0.7f);
    flat = flat < 0 ? 0 : flat > 1 ? 1 : flat;
    ds = (v < 0 ? -v : v) / (60.0f * (float)(gt4port_phys_div > 1 ? gt4port_phys_div : 1));
    if (!(ds < 2.0f))
        return;
    press = amount * 8.0f;
    press = press > 1 ? 1 : press;
    if (ds < 0.0005f && press < 0.2f) /* standing against it */
        return;
    gap = g_frame - g_slide[car][face].frame;
    fresh = !g_slide[car][face].slid || gap > 40; /* another touch than the last */
    if (fresh)
        g_slide[car][face].slid = 0.0f;
    else if (gap > 0) /* (a wall throws the car off a little each time: it drags along it between the touches too) */
        ds = (v < 0 ? -v : v) * (float)(gap > 15 ? 15 : gap) / 60.0f;
    g_slide[car][face].frame = g_frame;
    g_slide[car][face].slid += ds;
    reach = 0.3f + g_slide[car][face].slid * 0.8f;
    if (reach > 0.8f + 3.0f * flat)
        reach = 0.8f + 3.0f * flat;
    at[0] = along / half;
    at[1] = (v > 0 ? along - reach : along + reach) / half;
    at[2] = other < 0 ? 0.10f : 0.16f; /* a barrier's height; another car's bumpers and doors */
    at[3] = other < 0 ? 0.62f : 0.54f;
    at[4] = (ds * (0.22f + 0.80f * press) + (fresh ? 0.20f + 0.50f * press : 0.0f)) * (other < 0 ? 1.0f : 2.0f); /* (cars rub at about one speed: little sliding) */
    at[5] = 0.42f + 0.58f * press;
    gt4_scratch_rub(car, other < 0 ? 0 : 1 + other, face, at);
    if (logging() && (fresh || g_slide[car][face].slid - ds < (float)(int)g_slide[car][face].slid))
        gt4_dbg("damage: car %d scrapes %s face %d at (%.2f,%.2f) push (%.2f,%.2f) %.1f m/s, slid %.1f m, amount %.4f", car, other < 0 ? "a wall" : "a car", face,
                (double)cx, (double)cy, (double)px, (double)py, (double)v, (double)g_slide[car][face].slid, (double)amount);
}

static void compute_fx(gt4_damage_car *c);
static int octant(float x, float y)
{
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ay <= ax * 0.41421356f)
        return x > 0 ? 0 : 4;
    if (ax <= ay * 0.41421356f)
        return y > 0 ? 2 : 6;
    if (x > 0)
        return y > 0 ? 1 : 7;
    return y > 0 ? 3 : 5;
}

float gt4_damage_wall(int car, float cx, float cy, float sinH, float cosH, float dvx, float dvy, float invMass)
{
    float px, py, mag, amount, s;
    int k;
    if (!gt4_damage_on() || !(invMass > 0.0f))
        return 1.0f;
    mag = dvx * dvx + dvy * dvy;
    if (!(mag > 1e-12f))
        return 1.0f;
    /* the velocity change in the car's frame is the direction the wall pushed the car */
    px = sinH * dvx + cosH * dvy;
    py = -cosH * dvx + sinH * dvy;
    /* |dv| -> impulse -> the game's unit; sqrt without libm: Newton steps from a bound */
    s = mag > 1.0f ? mag : 1.0f;
    for (k = 0; k < 24; k++)
        s = 0.5f * (s + mag / s);
    amount = s / invMass / 15000.0f;
    {
        float inv = s > 1e-9f ? 1.0f / s : 0.0f;
        px *= inv;
        py *= inv;
    }
    /* the resolver's contact point was not available (0,0 in every logged wall hit): the wall is on the side opposite the push,
       so put the contact where the ray against the push leaves a car-sized box (half extents from the car-vs-car contacts:
       |x| up to ~0.9, |y| up to ~2.0 in the car frame, y towards the front) */
    if (cx == 0.0f && cy == 0.0f) {
        float ax = px < 0 ? -px : px, ay = py < 0 ? -py : py, tx = ax > 1e-4f ? 0.9f / ax : 1e9f, ty = ay > 1e-4f ? 2.0f / ay : 1e9f;
        float t = tx < ty ? tx : ty;
        cx = -px * t;
        cy = -py * t;
    }
    /* zone: UNVERIFIED label (8 + the contact's octant); the game's own edge numbers are only known for car-vs-car hits */
    g_wall_amount = amount;
    gt4_damage_hit(car, 8 + octant(cx, cy), amount, cx, cy, px, py);
    /* crush absorbs energy (GT4_DAMAGE_PHYSICS=1): the car keeps less of its speed in proportion to the hit and how crushed it
       already is. GT4's wall restitution is only 0.05, so the bounce is the push-off; FM1 has no such rule, this is ours. */
    if (gt4_damage_physics() && amount >= MIN_AMOUNT) {
        float a = amount > 2.0f ? 2.0f : amount;
        return 1.0f - 0.15f * a * (0.5f + 0.5f * gt4_damage_crush(car));
    }
    return 1.0f;
}

void gt4_damage_repair(int car, float fraction)
{
    gt4_damage_car *c;
    int j, z;
    float keep;
    if (!gt4_damage_on() || car < 0 || car >= GT4_GRID_MAX)
        return;
    c = &g_car[car];
    keep = fraction >= 1.0f ? 0.0f : 1.0f - fraction;
    gt4_scratch_heal(car, &keep);
    if (!c->ndents && !c->nscuffs)
        return;
    for (z = 0; z < GT4_DMG_ZONES; z++)
        c->zone[z] *= keep;
    for (j = 0; j < c->ndents; j++)
        c->dents[j].amount *= keep;
    for (j = 0; j < c->nscuffs; j++)
        c->scuffs[j].s *= keep;
    /* drop what is mended: dents under a few cm, scuffs nearly gone */
    for (j = 0; j < c->ndents;)
        if (c->dents[j].amount < 0.015f) {
            c->dents[j] = c->dents[--c->ndents];
        } else
            j++;
    for (j = 0; j < c->nscuffs;)
        if (c->scuffs[j].s < 0.03f) {
            c->scuffs[j] = c->scuffs[--c->nscuffs];
        } else
            j++;
    if (!c->ndents && !c->nscuffs) /* nothing left to see: nothing left to feel either */
        for (z = 0; z < GT4_DMG_ZONES; z++)
            c->zone[z] = 0.0f;
    compute_fx(c);
    c->hits++; /* tells the model side to rebuild */
    if (logging() && !c->ndents && !c->nscuffs)
        gt4_dbg("damage: car %d repaired in the pits, crush left %.3f", car, (double)gt4_damage_crush(car));
}

void gt4_damage_note_restitution(float stock, float used, float crush)
{
    static int n;
    if (logging() && n < 8) {
        n++;
        gt4_dbg("damage: car-vs-car restitution stock %.3f used %.3f (crush %.2f)", (double)stock, (double)used, (double)crush);
    }
}

const float *gt4_damage_fx(int car)
{
    if (!gt4_damage_physics() || car < 0 || car >= GT4_GRID_MAX || !g_car[car].fxOn)
        return 0;
    return g_car[car].fx;
}

float gt4_damage_steer_bias(int car)
{
    const float *f = gt4_damage_fx(car);
    return f ? f[FX_STEER] : 0.0f;
}

/* a hit gives the car a short hop and a pitch/roll kick (the planar impulse never does): item+0x3CC is the vertical velocity the next
   sync reads back, car+0x684/0x688 the pitch and roll rates the body integrates (a front hit: nose up; a right hit: right side up) */
void gt4_damage_lift(char *item, float amount, float cx, float cy)
{
    char *car;
    float a, vz, pr, rr;
    if (!gt4_damage_physics() || !(amount >= MIN_AMOUNT))
        return;
    car = *(char **)(item + 0x450);
    if (!car || *(unsigned short *)(car + 0x104 + 0x4BA) != 0)
        return;
    a = amount > 2.0f ? 2.0f : amount;
    vz = *(float *)(item + 0x3CC) + (0.8f * a > 1.5f ? 1.5f : 0.8f * a);
    *(float *)(item + 0x3CC) = vz > 2.0f ? 2.0f : vz;
    pr = *(float *)(car + 0x684) + 0.35f * a * (cy / 2.0f);
    rr = *(float *)(car + 0x688) - 0.70f * a * (cx / 0.9f);
    *(float *)(car + 0x684) = pr > 1.5f ? 1.5f : pr < -1.5f ? -1.5f : pr;
    *(float *)(car + 0x688) = rr > 3.0f ? 3.0f : rr < -3.0f ? -3.0f : rr;
}

void gt4_damage_set_particles(void *mgr)
{
    g_particles = mgr;
}

void gt4_damage_emit_fx(int car, char *item)
{
    gt4_damage_car *c;
    float a, s, co, h, lx, ly, wx, wy, wz, dx, dy, pos[3], vel[3], ground[4];
    char *obj, *course;
    int count, id, kind;
    if (!gt4_damage_on() || car < 0 || car >= GT4_GRID_MAX)
        return;
    c = &g_car[car];
    {
        float vx = *(float *)(item + 0x3C4), vy = *(float *)(item + 0x3C8), v2 = vx * vx + vy * vy, r = v2 > 1.0f ? v2 : 1.0f;
        int q;
        for (q = 0; q < 12; q++)
            r = 0.5f * (r + v2 / r);
        g_speed[car] = v2 > 1e-6f ? r : 0.0f;
        g_state[car][0] = *(float *)(item + 0x390);
        g_state[car][1] = *(float *)(item + 0x394);
        g_state[car][2] = *(float *)(item + 0x39C);
        g_state[car][3] = vx;
        g_state[car][4] = vy;
    }
    if (!c->fxNew)
        return;
    c->fxNew = 0;
    a = c->fxAmount;
    c->fxAmount = 0.0f;
    if (car == 0)
        gt4_impact_fx(a);
    obj = *(char **)(item + 0x450);
    if (!g_particles || !obj || a < 0.04f)
        return;
    h = *(float *)(item + 0x39C);
    s = func_0057D1F0(h);
    co = func_0057D2B8(h);
    lx = c->fxX;
    ly = c->fxY;
    wx = *(float *)(item + 0x390) + (s * lx - co * ly);
    wy = *(float *)(item + 0x394) + (co * lx + s * ly);
    wz = *(float *)(obj + 0x10C) + 0.35f;
    dx = s * c->fxPx - co * c->fxPy;
    dy = co * c->fxPx + s * c->fxPy;
    /* physics is Z-up; the particle manager takes the render axes (x, z, -y) */
    pos[0] = wx;
    pos[1] = wz;
    pos[2] = -wy;
    vel[0] = dx * (2.0f + 2.0f * a);
    vel[1] = 2.0f + 1.5f * a;
    vel[2] = -dy * (2.0f + 2.0f * a);
    count = a >= 0.15f ? 4 + (int)(a * 20.0f) : 3;
    if (count > 24)
        count = 24;
    /* the road under the hit; off it, level ground at the car's height */
    course = *(char **)(obj + 8);
    id = *(int *)(obj + 0x5AC);
    if (course)
        func_00395930(course, pos, &id, &kind, ground);
    if (!course || id < 0 || !(ground[1] > 0.3f)) {
        ground[0] = 0.0f;
        ground[1] = 1.0f;
        ground[2] = 0.0f;
        ground[3] = -(wz - 0.35f);
    }
    func_003C24A8(g_particles, pos, vel, ground, count);
}

float gt4_damage_friction(void)
{
    return (float)gt4_damage_param_host(4) * 0.01f;
}

int gt4_damage_physics(void)
{
    return gt4port_damage_full;
}

/* how crushed a car is so far, 0..1: its worst zone */
float gt4_damage_crush(int car)
{
    float m = 0.0f;
    int z;
    if (car < 0 || car >= GT4_GRID_MAX)
        return 0.0f;
    for (z = 0; z < GT4_DMG_ZONES; z++)
        if (g_car[car].zone[z] > m)
            m = g_car[car].zone[z];
    return m;
}

int gt4_damage_dumping(void)
{
    return gt4_damage_on() && (gt4_damage_host() & 4) != 0;
}

void gt4_damage_dump_item(int i, unsigned item, unsigned car450, unsigned b8a8, float fx, float fz, float fy, float x, float y, float z, float ang)
{
    if (i < 0 || i >= 32 || (g_dumped & (1u << i)))
        return;
    g_dumped |= 1u << i;
    gt4_dbg("damage: item %d at %08x car450 %08x b8a8 %08x extents fx %.2f fz %.2f fy %.2f pos %.2f %.2f %.2f ang %.3f", i, item, car450, b8a8,
            (double)fx, (double)fz, (double)fy, (double)x, (double)y, (double)z, (double)ang);
}

/* paint scuffs: any contact leaves one (they merge within 0.25 m and build up), far more readily than a dent (FM1's scratch mask is
   wider than its crush radius and needs a tenth of the impact) */
static void add_scuff(gt4_damage_car *c, const gt4_dent *src)
{
    int j;
    float s = src->amount * 0.6f;
    if (s > 1.0f)
        s = 1.0f;
    for (j = 0; j < c->nscuffs; j++) {
        float dx = c->scuffs[j].x - src->x, dy = c->scuffs[j].y - src->y;
        if (dx * dx + dy * dy < 0.0625f) {
            c->scuffs[j].s += s;
            if (c->scuffs[j].s > 2.0f)
                c->scuffs[j].s = 2.0f;
            return;
        }
    }
    if (c->nscuffs < GT4_DMG_SCUFFS) {
        c->scuffs[c->nscuffs].x = src->x;
        c->scuffs[c->nscuffs].y = src->y;
        c->scuffs[c->nscuffs].s = s;
        c->nscuffs++;
    }
}

/* the damage's effect on driving, after FM1's DamageDef tables (steering, engine, drag, downforce, tyres, brakes): regions from the
   dents' car-frame contact points (+y front, +x right), each dent's severity from its summed amount */
static float sev_of(float amount)
{
    float s = amount * 0.2f;
    return s > 1.0f ? 1.0f : s;
}
static float clamp1(float v)
{
    return v > 1.0f ? 1.0f : v;
}
static void compute_fx(gt4_damage_car *c)
{
    float front = 0, rear = 0, left = 0, right = 0, corner[4] = {0, 0, 0, 0};
    int j, w;
    for (j = 0; j < c->ndents; j++) {
        const gt4_dent *d = &c->dents[j];
        float s = sev_of(d->amount);
        if (d->y > 0.6f) front += s;
        if (d->y < -0.6f) rear += s;
        if (d->x < -0.45f) left += s;
        if (d->x > 0.45f) right += s;
        corner[(d->y >= 0 ? 0 : 2) + (d->x >= 0 ? 1 : 0)] += s;
    }
    front = clamp1(front);
    rear = clamp1(rear);
    left = clamp1(left);
    right = clamp1(right);
    {
        float side = left > right ? left : right, e = 1.0f - 0.20f * front - 0.14f * rear;
        c->fx[FX_ENG] = e < 0.6f ? 0.6f : e;
        c->fx[FX_DRAG] = 1.0f + 0.28f * front + 0.18f * side;
        c->fx[FX_DFF] = 1.0f - 0.25f * front;
        c->fx[FX_DFR] = 1.0f - 0.30f * rear;
        c->fx[FX_RR] = 1.0f + 0.10f * (front + rear);
        for (w = 0; w < 4; w++) {
            float k = clamp1(corner[w]);
            c->fx[FX_GRIP0 + w] = 1.0f - 0.20f * k;
            c->fx[FX_BRK0 + w] = 1.0f - 0.25f * k;
        }
        c->fx[FX_STEER] = 0.07f * (right - left) * (gt4_damage_param_host(2) < 0 ? -1.0f : 1.0f);
    }
    c->fxOn = 1;
}

void gt4_damage_commit(int cars)
{
    int i, z, k;
    if (!gt4_damage_on())
        return;
    if (cars > GT4_GRID_MAX)
        cars = GT4_GRID_MAX;
    g_frame++;
    for (i = 0; i < cars; i++) {
        gt4_damage_car *c = &g_car[i];
        if (!c->npending)
            continue;
        for (z = 0; z < GT4_DMG_ZONES; z++) {
            if (c->pend[z] > 0.0f) {
                c->zone[z] += c->pend[z] * CRUSH_PER_AMOUNT;
                if (c->zone[z] > 1.0f)
                    c->zone[z] = 1.0f;
                c->pend[z] = 0.0f;
            }
        }
        for (k = 0; k < c->npending; k++) {
            gt4_dent *src = &c->pending[k];
            int j, merged = 0;
            for (j = 0; j < c->ndents; j++) {
                float dx = c->dents[j].x - src->x, dy = c->dents[j].y - src->y;
                if (dx * dx + dy * dy < MERGE_DIST2) {
                    c->dents[j].amount += src->amount;
                    merged = 1;
                    break;
                }
            }
            if (!merged && c->ndents < GT4_DMG_DENTS)
                c->dents[c->ndents++] = *src;
            add_scuff(c, src);
            if (src->amount > c->fxAmount) {
                c->fxAmount = src->amount;
                c->fxX = src->x;
                c->fxY = src->y;
                c->fxPx = src->px;
                c->fxPy = src->py;
                c->fxNew = 1;
            }
            c->hits++;
            if (logging())
                gt4_dbg("damage: car %d zone %d amount %.3f at (%.2f,%.2f) push (%.2f,%.2f) crush %.2f hits %d dents %d", i, src->zone,
                        (double)src->amount, (double)src->x, (double)src->y, (double)src->px, (double)src->py, (double)c->zone[src->zone], c->hits, c->ndents);
        }
        compute_fx(c);
        c->npending = 0;
    }
}
