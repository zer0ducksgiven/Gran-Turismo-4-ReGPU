/* The car a driver may glance at (func_0040D800, asked by func_0040DDC0; out: how far off it is in the driver's own space):
   the nearest other in the race. 128 cars asked each of the others where it is, 16,000 times a step: where they are is read
   once for all of them (gt4_glance_take, before func_0034DB30's pass over the drivers), the near ones are found in host floats,
   and the nearest of those by the EE's sums, as the game does it. */
#include "../include/grid_ext.h"
typedef unsigned char u8;
typedef unsigned int u32;
typedef struct { char pad[0x544]; u8 id, out; } Car;
typedef struct { char pad[0xF8A0]; int count; } Race;
extern Car *func_0034C190(Race *, int);
extern float func_00344798(Car *, float); /* where it is: x, y, z */
extern float func_003447F8(Car *, float);
extern float func_00344828(Car *, float);
extern int func_0040D618(void *, Car *, Car *);
extern int gt4_nearest_of(const float *at, const u8 *ids, const u8 *left_out, int n, int me, const float *from, u8 *out); /* src/hal/car_pool.cpp */
extern u32 gt4_ee_add(u32 a, u32 b), gt4_ee_sub(u32 a, u32 b), gt4_ee_mul(u32 a, u32 b); /* ee_float.c */

static struct { Race *race; int n; float at[3][GT4_GRID_MAX]; u8 id[GT4_GRID_MAX], out[GT4_GRID_MAX]; } g_seen;

/* race 0: the pass is over */
void gt4_glance_take(Race *race)
{
    int j;
    g_seen.race = 0;
    if (!race || race->count > GT4_GRID_MAX)
        return;
    for (j = 0; j < race->count; j++) {
        Car *c = func_0034C190(race, j);
        g_seen.id[j] = c->id;
        g_seen.out[j] = c->out;
        g_seen.at[0][j] = func_00344798(c, 0.0f);
        g_seen.at[1][j] = func_003447F8(c, 0.0f);
        g_seen.at[2][j] = func_00344828(c, 0.0f);
    }
    g_seen.n = race->count;
    g_seen.race = race;
}

static u32 bits(float f) { union { float f; u32 u; } v; v.f = f; return v.u; }

/* the square of how far car j is, the EE's */
static float apart(const float *from, int j)
{
    union { float f; u32 u; } v;
    const u32 x = gt4_ee_sub(bits(from[0]), bits(g_seen.at[0][j]));
    const u32 y = gt4_ee_sub(bits(from[1]), bits(g_seen.at[1][j]));
    const u32 z = gt4_ee_sub(bits(from[2]), bits(g_seen.at[2][j]));
    v.u = gt4_ee_add(gt4_ee_add(gt4_ee_mul(x, x), gt4_ee_mul(y, y)), gt4_ee_mul(z, z));
    return v.f;
}

Car *func_0040D800(void *out, Car *car, Race *race)
{
    float from[3], best = 0.0f;
    u8 close[GT4_GRID_MAX];
    int n, k, all, taken, which = -1;
    Car *other;
    if (!race || car->out)
        return 0;
    taken = g_seen.race == race && g_seen.n == race->count;
    if (!taken)
        gt4_glance_take(race);
    if (!g_seen.race)
        return 0;
    from[0] = func_00344798(car, 0.0f);
    from[1] = func_003447F8(car, 0.0f);
    from[2] = func_00344828(car, 0.0f);
    n = gt4_nearest_of(g_seen.at[0], g_seen.id, g_seen.out, g_seen.n, car->id, from, close);
    all = n < 0; /* (a place that is no number: every car is looked at) */
    if (all)
        n = g_seen.n;
    for (k = 0; k < n; k++) {
        const int j = all ? k : close[k];
        float d;
        if (g_seen.id[j] == car->id || g_seen.out[j])
            continue;
        d = apart(from, j);
        if (which < 0 || d < best) {
            which = g_seen.id[j];
            best = d;
        }
    }
    if (!taken)
        gt4_glance_take(0);
    if (which < 0)
        return 0;
    other = func_0034C190(race, which);
    func_0040D618(out, car, other);
    return other;
}
