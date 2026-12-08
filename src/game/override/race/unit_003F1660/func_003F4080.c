#include "grid_ext.h"
struct B { char pad[0xCCA4]; unsigned char cell[1][6]; };
void func_003F4080(struct B *b, int row, int col, unsigned char v)
{
    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    *(unsigned char *)gt4_grid_pair(b, 0xCCA4, 1, row, col) = v;
}
