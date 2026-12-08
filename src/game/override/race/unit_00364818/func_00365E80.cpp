/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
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

extern "C" void func_00365E80(Ctx *ctx) {
    int i, j;
    int n = ctx->n;
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) {
            if (i != j) {
                struct { int v; char pad[60]; } v__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
                int &v = v__gt4buf.v;
                struct { f32 v; char pad[60]; } d__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
                f32 &d = d__gt4buf.v;
                char *pj = func_0034C190(ctx, j) + 0x104;
                char *pi = func_0034C190(ctx, i) + 0x104;
                DynamicsConductor__ComputeDifference(ctx, pj, pi, &v, &d);
                if (v >= 0x80)
                    v = 0x7F;
                else if (v < -0x7F)
                    v = -0x7F;
                /* GT4 port: grid > 6 cars: the two 6 x 6 tables are N x N when the grid is on */
                *(u8 *)gt4_grid_pair(ctx, 0xCCC8, 1, i, j) = (u8)v;
                *(f32 *)gt4_grid_pair(ctx, 0xCCEC, 4, i, j) = d;
            }
        }
    }
}
