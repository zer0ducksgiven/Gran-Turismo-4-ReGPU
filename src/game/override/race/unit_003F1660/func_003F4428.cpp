#include "types.h"
#include "grid_ext.h"

struct Obj {
    char pad[0xCC14];
    f32 arr[1][6];
};

extern "C" void func_003F4428(Obj *arg0, int arg1, int arg2, f32 fparg0) {
    /* GT4 port: grid > 6 cars: the 6 x 6 table is N x N when the grid is on */
    *(f32 *)gt4_grid_pair(arg0, 0xCC14, 4, arg1, arg2) = fparg0;
}
