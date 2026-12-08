/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
static inline int count() { return 2; }
/* GT4 port: grid > 6 cars: driver/crew model buffer table with one row per car (rows of {base, slot0, slot1}) */
extern "C" int gt4_grid_model_tbl[GT4_GRID_MAX * 3];
extern "C" int func_003ED7C0(int *self) {
    int rows = 6;
    if (gt4_grid_on()) { self = gt4_grid_model_tbl; rows = gt4_grid_cars(); }
    volatile int *record = self;
    int row = 0;
    int index = 0;
    int slots = (int)self + 4;
    do {
        if (*record != 0) {
            int *slot = (int *)(index * 4 + slots);
            int n = 0;
            for (; n < count(); n++, slot++) {
                if (*slot == 0) {
                    int value = *record + n * 0x4b000;
                    *slot = value;
                    return value;
                }
            }
        }
        row++;
        record += 3;
        index += 3;
    } while (row < rows);
    return 0;
}
