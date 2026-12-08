#include "types.h"
#include "grid_ext.h"

struct B {
    char pad[0xCCC8];
    s8 cell[1][6];
};

extern "C" int func_00365FC8(struct B *arg0, int row, int col) { s8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    return *(s8 *)gt4_grid_pair(arg0, 0xCCC8, 1, row, col);

#undef return
}
