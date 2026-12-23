/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "rygar.h"
typedef short s16;
typedef int s32;

struct VEntry {
    s16 delta;
    s16 index;
    s32 (*fn)(void *, void *);
};

struct RaceLicenseLayout {
    char pad0[0x64];
    VEntry *vtbl;
};

extern "C" int RaceBase__getRaceModeKeyString(int arg0);

extern "C" int RaceLicense__getRaceModeKey(RaceLicenseLayout *arg0, void *arg1) {
    VEntry *e = &arg0->vtbl[96];
    s32 r = e->fn((char *)arg0 + e->delta, arg1);
    if (const char *trial = gt4_rygar_ce_name(*(int *)arg1)) { /* GT4 port (Rygar Edition): "Sector 1", not "B" License 1 */
        *(int *)arg1 = -1;
        return (int)trial;
    }
    return RaceBase__getRaceModeKeyString(r);
}
