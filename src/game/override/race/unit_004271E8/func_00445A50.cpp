#include "paints.h"
extern void *D_0062378C;
extern char D_006235A8[];
struct Car { char pad[0x10]; unsigned long long variation; };

extern "C" int func_00443FB8(void *, long long);
extern "C" int func_004458D0(void *a0, int a1, void *out);
extern "C" const char *func_00449CD8(void *a0, int a1);

/* A paint's name. GT4 port: the player's own have theirs from their file */
extern "C" const char *func_00445A50(void *arg0, int arg1) {
    unsigned char buf[0x40];
    Car *car = (Car *)arg0;
    int n = func_00443FB8(D_006235A8, (long long)car->variation);
    int paint = arg1 < n ? -1 : gt4_paint_find((unsigned)car->variation, arg1 - n);
    if (paint >= 0) return gt4_paint_name(paint);
    func_004458D0(arg0, arg1, buf);
    return func_00449CD8(D_0062378C, *(int *)(buf + 0xC));
}
