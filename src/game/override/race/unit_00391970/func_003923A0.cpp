#include "types.h"
#include "grid_ext.h"

extern s32 D_00623A38; /* the next free sound RAM address for a car's sound bank */

struct Obj003923A0 {
    u8 pad0[0xAF4];
    s32 unkAF4;
};

extern "C" s32 func_00462798(s32 arg0);

/* GT4 port: grid > 6 cars. Each car's sound bank takes 0x25800 bytes of sound RAM from 0x0AC000;
 * six fill it to 0x18D000, where the course's sounds go, and the race's sound effects sit at
 * 0x1E0000. A seventh car's bank went over those, and from the eleventh on past the end of the
 * 2 MB, wrapping onto the effects at the bottom: the pause sound then played other data and
 * droned on. Cars past the sixth share the bank of one of the first six (gt4_grid_bank), and
 * func_003923D0 loads that car's sound files into it, so they sound like it. */
static s32 g_bankBase[GT4_GRID_GAME];
static void *g_bankOwner[GT4_GRID_GAME];
static s32 g_bankCount, g_bankNext;

/* the bank (0..5) a car's sound RAM address is, and whether the car owns it (-1: not one) */
extern "C" int gt4_grid_bank(void *self, s32 base, int *owner)
{
    for (int i = 0; i < GT4_GRID_GAME && i < g_bankCount; i++)
        if (g_bankBase[i] == base) {
            *owner = g_bankOwner[i] == self;
            return i;
        }
    return -1;
}

extern "C" void func_003923A0(struct Obj003923A0 *arg0) {
    s32 temp_v1 = D_00623A38;
    if (g_bankCount == 0 || temp_v1 != g_bankNext) /* the allocator was reset: a new race */
        g_bankCount = 0;
    if (gt4_grid_on() && g_bankCount >= GT4_GRID_GAME) {
        arg0->unkAF4 = g_bankBase[g_bankCount++ % GT4_GRID_GAME];
        g_bankNext = temp_v1; /* the allocator stays put */
        return;
    }
    if (g_bankCount < GT4_GRID_GAME)
        g_bankBase[g_bankCount] = temp_v1, g_bankOwner[g_bankCount] = arg0;
    g_bankCount++;
    g_bankNext = temp_v1 + 0x25800;
    arg0->unkAF4 = temp_v1;
    func_00462798(temp_v1 + 0x25800);
}
