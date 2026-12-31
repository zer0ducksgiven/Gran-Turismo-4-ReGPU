/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
extern "C" int Automobile__GetExplicitCurrentLap(void *);
extern "C" void *func_0034C190(void *, int);
extern "C" int func_003FA360(char *self, int row, unsigned char col, short *out) {
    *out = Automobile__GetExplicitCurrentLap(func_0034C190(self, row));
    if (gt4_grid_on()) {
        if ((unsigned)row >= GT4_GRID_MAX || col >= 16)
            return 0x157529FF;
        return ((int *)gt4_grid_slot(self, 0xD624, 64, row))[col];
    }
    return *(int *)(self + ((row * 16 + col) * 4) + 0xd624);
}
