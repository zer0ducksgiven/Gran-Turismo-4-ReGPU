#include "types.h"
#include "grid_ext.h"

struct B { char pad[0xCCEC]; f32 cell[1][6]; };

f32 func_00365FF0(struct B *b, int row, int col) {
    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    return *(f32 *)gt4_grid_pair(b, 0xCCEC, 4, row, col);
}
