#include "paints.h"
typedef int s32;

struct Car { char pad[0x10]; unsigned long long variation; };
extern "C" Car *func_00441248(void *a);
extern "C" s32 func_00445828(void *a);
extern "C" s32 func_00443FB8(void *, long long);
extern char D_006235A8[];

struct func_00145BE8_arg0 {
    char pad0[0x14];
    void *unk14;
};

/* How many paints the menus list. GT4 port: with the player's own, which come after all of the disc's */
extern "C" s32 func_00145BE8(func_00145BE8_arg0 *arg0) {
    Car *car = func_00441248(arg0->unk14);
    s32 own = gt4_paint_listed((unsigned)car->variation);
    return own ? func_00443FB8(D_006235A8, (long long)car->variation) + own : func_00445828(car);
}
