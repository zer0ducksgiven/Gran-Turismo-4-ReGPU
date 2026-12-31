#include "types.h"
#include "cheats.h"

struct Key {
    s32 a, b;
};

struct Obj {
    char pad[0x2408];
    s32 flag;
};

extern "C" int gt4_mod_course(unsigned low, unsigned high); /* src/hal/mod_cars.cpp */

extern "C" int gt4_specii_course(unsigned low, unsigned high); /* src/hal/vspec.cpp */

extern "C" void *func_005A3008(const void *, const void *, s32, s32, s32 (*)(const void *, const void *));
extern "C" s32 func_0042EA58(const void *, const void *);

extern "C" s32 func_0042EA80(Obj *self, unsigned long long key, void *table, s32 count) {
    if (self->flag != 0 || gt4_cheat_arcade_host()) /* GT4 port: or the Arcade cheat, which leaves the save alone */
        return 1;
    if (count == 0x80 && gt4_mod_course((unsigned)key, (unsigned)(key >> 32))) /* GT4 port: a mod's new track is never locked */
        return 1;
    if (count == 0x80 && gt4_specii_course((unsigned)key, (unsigned)(key >> 32))) /* nor Spec II's */
        return 1;
    return func_005A3008(&key, table, count, 8, func_0042EA58) != 0;
}
