#include "types.h"

// PORT: a mod's track can have a film of its own (src/hal/mod_cars.cpp): its place is then a number past the disc's
// end, which the player's side (src/hal/iop_cdvd.cpp) knows.
extern "C" int gt4_mod_film(const char *path, s32 *sector, s32 *size);

extern "C" {
int gt4_film_missing = 0; // PORT: the last film asked for isn't in the archives (read by mMoviePS2__virtual_18)
}

struct Frame {
    char obj[0xD0];
    s32 d0;
    s32 d4;
    s32 d8;
    s32 dc;
    char tail[0x150 - 0xE0];
};

extern "C" void func_004AFE28(void *self);
extern "C" s32 func_004AFA20(void *self, void *arg);
extern "C" void func_004AFE60(void *self, s32 mode);
extern "C" s32 func_004AFED8(void *self, void *name, s32 mode);
extern "C" s32 func_004AFF60(void *self);
extern "C" void func_005A609C(void *a, void *b);

extern "C" s32 func_0054E290(void *arg0, void *arg1, s32 *arg2, s32 *arg3, void *arg4) {
    struct Frame f;
    s32 var_s0;

    if (gt4_mod_film((const char *)arg1, arg2, arg3)) {
        *(char *)arg4 = 0;
        gt4_film_missing = 0;
        return 1;
    }

    *arg2 = *arg3 = 0; // PORT: (a film that isn't there, in an image without the second layer: no place, not what was in memory)
    *(char *)arg4 = 0;
    func_004AFE28(&f);
    var_s0 = 0;
    if (func_004AFED8(&f, arg1, 3) >= 0) {
        f.d0 = 0;
        var_s0 = func_004AFA20(&f, &f.d0) != 0;
        func_004AFF60(&f);
        *arg2 = f.d4;
        *arg3 = f.d8;
        func_005A609C(arg4, &f.dc);
    }
    func_004AFE60(&f, 2);
    gt4_film_missing = !var_s0;
    return var_s0;
}
