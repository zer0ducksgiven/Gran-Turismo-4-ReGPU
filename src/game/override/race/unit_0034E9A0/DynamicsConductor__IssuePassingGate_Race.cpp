/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
typedef unsigned int u32;
typedef unsigned char u8;
typedef short s16;
typedef signed char s8;

struct DC {
    char pad0[0xCDEC];
    u32 H[16][6];
    char padCF6C[0xD3EC - 0xCF6C];
    s16 E[16];
    u8 F[16];
    char padD41C[0xD44C - 0xD41C];
    u8 G[16];
    char padD45C[0xD48C - 0xD45C];
    s8 I[16][6];
    char padD4EC[0xD60C - 0xD4EC];
    u32 A[6];
    u32 B[6][16];
    u32 C[6][16];
    s16 D[6][16];
};

extern "C" void RaceDisplayLapDiffEvent__structor_0(DC *, int, int);

extern "C" void DynamicsConductor__IssuePassingGate_Race(DC *o, int idx, int lap, int k, u32 t) {
    if (!gt4_grid_on()) {
        u32 d = t - o->A[idx];
        o->B[idx][k] = d;
        o->A[idx] = t;
        if (d < o->C[idx][k]) {
            o->C[idx][k] = d;
            o->D[idx][k] = lap;
        }
        s16 e = o->E[k];
        if (e < lap) {
            o->E[k] = lap;
            o->F[k] = 1;
            o->G[k] = 0;
            o->H[k][0] = t;
            o->I[k][0] = idx;
            return;
        }
        if (lap == e) {
            int f = (s8)o->F[k];
            int pos;
            if (f == (s8)o->G[k]) {
                pos = f;
            } else {
                pos = f;
                int start = (s8)o->G[k];
                while (start < pos && t < o->H[k][pos - 1])
                    pos--;
                int n = (s8)o->F[k];
                while (pos < n) {
                    o->H[k][n] = o->H[k][n - 1];
                    n--;
                }
            }
            f = pos;
            o->H[k][f] = t;
            o->I[k][pos] = idx;
            o->F[k]++;
            return;
        }
        RaceDisplayLapDiffEvent__structor_0(o, idx, e - lap);
        return;
    }
    /* GT4 port: grid > 6 cars: store per-car sector times in gt4_grid_slot and passing-gate order in overflow tables. */
    if ((unsigned)idx >= GT4_GRID_MAX || (unsigned)k >= 16u)
        return;
    u32 *a = (u32 *)gt4_grid_slot(o, 0xD60C, 4, idx);
    u32 *b = (u32 *)gt4_grid_slot(o, 0xD624, 64, idx);
    u32 *c = (u32 *)gt4_grid_slot(o, 0xD7A4, 64, idx);
    s16 *dlap = (s16 *)gt4_grid_slot(o, 0xD924, 32, idx);
    u32 d = t - *a;
    b[k] = d;
    *a = t;
    if (d < c[k]) {
        c[k] = d;
        dlap[k] = (s16)lap;
    }
    s16 e = o->E[k];
    if (e < lap) {
        o->E[k] = (s16)lap;
        o->F[k] = 1;
        o->G[k] = 0;
        *gt4_grid_gate_time(o, k, 0) = t;
        *gt4_grid_gate_car(o, k, 0) = (u8)idx;
        return;
    }
    if (lap == e) {
        int f = o->F[k];
        if (f >= GT4_GRID_MAX)
            return;
        int start = o->G[k];
        int pos = f;
        if (f != start) {
            while (start < pos && t < *gt4_grid_gate_time(o, k, pos - 1))
                pos--;
            for (int n = f; pos < n; n--) {
                *gt4_grid_gate_time(o, k, n) = *gt4_grid_gate_time(o, k, n - 1);
                *gt4_grid_gate_car(o, k, n) = *gt4_grid_gate_car(o, k, n - 1);
            }
        }
        *gt4_grid_gate_time(o, k, pos) = t;
        *gt4_grid_gate_car(o, k, pos) = (u8)idx;
        o->F[k] = (u8)(f + 1);
        return;
    }
    RaceDisplayLapDiffEvent__structor_0(o, idx, e - lap);
}
