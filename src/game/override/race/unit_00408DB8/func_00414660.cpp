#include "grid_ext.h"
/* The AI's car-pair overtaking table (DynamicsConductor +0xCD7C: the conductor, then cost[6][6] (u16) at
   +0xCD80 and flag[6][6] (u8) at +0xCDC8): cleared at the start of a race. GT4 port: grid > 6 cars: the
   pairs live in an N x N copy (gt4_grid_pair) */
struct Info {
    char pad0[0xF8A0];
    int size;
};

struct Grid {
    Info *info;
    unsigned short cost[6][6];
    unsigned char flag[6][6];
};

#define COST(i, j) (*(unsigned short *)gt4_grid_pair(g->info, 0xCD80, 2, (i), (j)))
#define FLAG(i, j) (*(unsigned char *)gt4_grid_pair(g->info, 0xCDC8, 1, (i), (j)))

extern "C" void func_00414660(Grid *g) {
    int n = g->info->size;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            COST(i, j) = 0;
            FLAG(i, j) = 0;
        }
    }
}
