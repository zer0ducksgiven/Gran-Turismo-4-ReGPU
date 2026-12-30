/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct Car { char p[0x5B2]; unsigned char f5B2; };
extern "C" Car *func_0034C190(void *, int);
extern "C" int Automobile__GetExplicitCurrentLap(Car *);

extern "C" int func_003FA3D0(char *base, int i, unsigned char j, unsigned short *out1, int *out2)
{
    Car *c = func_0034C190(base, i);
    int n = Automobile__GetExplicitCurrentLap(c) - (j >= c->f5B2);
    if (gt4_grid_on()) {
        if ((unsigned)i >= GT4_GRID_MAX || j >= 16) {
            *out1 = (unsigned short)-1;
            *out2 = 0;
            return 0x157529FF;
        }
        unsigned short v = ((unsigned short *)gt4_grid_slot(base, 0xD924, 32, i))[j];
        *out1 = v;
        *out2 = (short)v == n;
        return ((int *)gt4_grid_slot(base, 0xD7A4, 64, i))[j];
    }
    int k = i * 16 + j;
    base += 4;
    unsigned short v = *(unsigned short *)(base + k * 2 + 0xD920);
    *out1 = v;
    *out2 = (short)v == n;
    return *(int *)(base + k * 4 + 0xD7A0);
}
