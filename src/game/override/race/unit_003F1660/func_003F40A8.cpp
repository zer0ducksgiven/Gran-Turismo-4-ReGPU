#include "types.h"
#include "grid_ext.h"

struct B {
    char pad[0xCCA4];
    u8 cell[1][6];
};

extern "C" unsigned int func_003F40A8(struct B *arg0, int row, int col) { u8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    return *(u8 *)gt4_grid_pair(arg0, 0xCCA4, 1, row, col);

#undef return
}
