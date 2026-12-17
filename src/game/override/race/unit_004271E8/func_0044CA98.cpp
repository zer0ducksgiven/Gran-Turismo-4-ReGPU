#include "grid_ext.h"
extern int D_00623810;

extern "C" void func_00346610(int w, int h);
extern "C" void func_00394B10(int size);
extern "C" void func_00394C10(...);
void func_003B1CB8(...);
extern "C" void func_003ED948(int slot);
extern "C" void func_00462E10(...);

extern "C" void func_0044CA98(int arg0, int arg1, int arg2, int arg3) {
    gt4_grid_refresh();
    /* GT4 port: grid > 6 cars: one driver/crew arena unit per car of the grid */
    if (gt4_grid_on() && arg2 < gt4_grid_cars())
        arg2 = gt4_grid_cars();
    D_00623810 = arg3;
    func_00394B10(arg3);
    func_003ED948(arg2);
    func_003B1CB8(arg0, arg1, arg2, arg3);
    func_00346610(arg0, arg1);
    func_00394C10(arg0, arg1, arg2, arg3);
    func_00462E10(arg0, arg1, arg2, arg3);
}
