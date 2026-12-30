/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
#include "rygar.h"
typedef unsigned char u8;
typedef float f32;

struct Ctx {
    char pad0[0xCCC8];
    u8 b[6][6];
    f32 f[6][6];
    char padCD7C[0xF8A0 - 0xCD7C];
    int n;
};

extern "C" char *func_0034C190(Ctx *, int);
extern "C" void DynamicsConductor__ComputeDifference(Ctx *, void *, void *, int *, f32 *) throw();

extern "C" void gt4_cars_run(int first, int n, void (*body)(void *, int), void *arg) throw(); /* src/hal/car_pool.cpp */
extern "C" unsigned gt4_cars_passes(void) throw();

/* GT4 port: a row a car, on several cores in a big field; it reads the cars and writes its own row of the two tables */
struct Gaps { Ctx *ctx; int n, side; u8 *laps; f32 *gap; char *car[GT4_GRID_MAX]; };
static void row(void *a, int i) {
    Gaps *s = (Gaps *)a;
    for (int j = 0; j < s->n; j++) {
        if (i != j) {
            struct { int v; char pad[60]; } v__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
            int &v = v__gt4buf.v;
            struct { f32 v; char pad[60]; } d__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
            f32 &d = d__gt4buf.v;
            DynamicsConductor__ComputeDifference(s->ctx, s->car[j], s->car[i], &v, &d);
            if (v >= 0x80)
                v = 0x7F;
            else if (v < -0x7F)
                v = -0x7F;
            s->laps[i * s->side + j] = (u8)v;
            s->gap[i * s->side + j] = d;
        }
    }
}

extern "C" void func_00365E80(Ctx *ctx) {
    Gaps s;
    int i;
    s.ctx = ctx;
    s.n = ctx->n > GT4_GRID_MAX ? GT4_GRID_MAX : ctx->n;
    /* GT4 port: grid > 6 cars: the two 6 x 6 tables are N x N when the grid is on */
    s.side = gt4_grid_on() ? GT4_GRID_MAX : GT4_GRID_GAME;
    s.laps = (u8 *)gt4_grid_pair(ctx, 0xCCC8, 1, 0, 0);
    s.gap = (f32 *)gt4_grid_pair(ctx, 0xCCEC, 4, 0, 0);
    for (i = 0; i < s.n; i++)
        s.car[i] = func_0034C190(ctx, i) + 0x104;
    if (s.n > GT4_GRID_GAME && (gt4_cars_passes() >> 26 & 1) && !gt4_rygar_roll_busy())
        gt4_cars_run(0, s.n, row, &s);
    else
        for (i = 0; i < s.n; i++)
            row(&s, i);
}
