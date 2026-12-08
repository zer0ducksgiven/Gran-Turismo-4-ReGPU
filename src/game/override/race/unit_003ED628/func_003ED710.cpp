/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
static inline int count() { return 2; }
/* GT4 port: grid > 6 cars: the bigger model buffer table lives here, shared by func_003ED7C0/768/848 */
extern "C" { int gt4_grid_model_tbl[GT4_GRID_MAX * 3]; }
extern "C" void func_003ED710(int *p) {
    int *slots = p + 1;
    for (int i = 0; i < 6; ++i) {
        int *q = slots;
        for (int n = 0; n < count(); n++) {
            *q = 0;
            ++q;
        }
        p[i * 3] = 0;
        slots += 3;
    }
    /* GT4 port: grid > 6 cars: clear the big table too */
    if (gt4_grid_on()) {
        for (int i = 0; i < GT4_GRID_MAX * 3; i++)
            gt4_grid_model_tbl[i] = 0;
    }
}
