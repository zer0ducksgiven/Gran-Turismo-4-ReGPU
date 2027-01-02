#include "types.h"

struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *);
};

struct MoviePS2 {
    s32 unk0;
    char *vtbl;
    s32 unk8;
    s32 unkC;
    s32 unk10;
};

extern "C" int gt4_film_missing; /* ../../libstream/unit_0054DF90/func_0054E290.cpp */

/* Whether the film has just ended, once: it has to be seen playing first (unkC).
   PORT: a film that isn't there (an image without the second layer) never plays. It has ended too: the opening film's page
   otherwise stayed, black, until a button. */
extern "C" s32 mMoviePS2__virtual_18(MoviePS2 *arg0) {
    VEntry *e = (VEntry *)(arg0->vtbl + 0x90);
    if (arg0->unkC == 0) {
        if (e->fn((char *)arg0 + e->delta) == 0 || (arg0->unk8 && gt4_film_missing)) {
            arg0->unkC = 1;
        }
        return 0;
    }
    if (e->fn((char *)arg0 + e->delta) != 0) {
        if (arg0->unk10 == 0) {
            arg0->unk10 = 1;
            return 1;
        }
    }
    return 0;
}
