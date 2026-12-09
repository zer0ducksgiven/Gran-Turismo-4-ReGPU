/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;
typedef float f32;

struct Sub {
    char pad0[8];
    char **tab;
};

struct Info {
    char pad0[0x60];
    Sub *sub;
};

#include "grid_ext.h"
extern char RaceInformation__random[];

extern "C" s32 SPEC_DATABASE__RaceSpec__getEnemyCount(void *);
extern "C" long long SPEC_DATABASE__RaceSpec__getEnemyCode(void *, s32);
extern "C" s32 SPEC_DATABASE__RaceSpec__getEnemy(void *, s32, void *);
extern "C" s32 SPEC_DATABASE__IsDisabledCar(unsigned long long);
extern "C" f32 func_00578598(void *);
extern "C" void func_0040AA48(Info *, void *);

static inline s32 *next(s32 *p) { return p + 1; }

extern "C" void RaceInformation__randomEnemyPickup(void *spec, Info *info, s32 *enemies, s32 count) {
    s32 n = SPEC_DATABASE__RaceSpec__getEnemyCount(spec);
    /* GT4 port: grid > 6 cars: no enemy list (failed load gives n <= 0) -> keep the entries as they are */
    if (n <= 0 && gt4_grid_on()) return;
    if (count > 0) {
        s32 *used = (s32 *)__builtin_alloca(n * 4);
        s32 remaining = n;
        s32 i;
        for (i = 0; i < n; i++) {
            s32 d = SPEC_DATABASE__IsDisabledCar(SPEC_DATABASE__RaceSpec__getEnemyCode(spec, i));
            used[i] = d;
            if (d != 0) remaining--;
        }
        if (count > 0) {
            f32 fn = (f32)n;
            s32 *e = enemies;
            for (i = count; i != 0; i--) {
                char *p = info->sub->tab[*e] + 0x20;
                s32 idx = (s32)(func_00578598(RaceInformation__random) * fn);
                /* GT4 port: grid > 6 cars: a grid bigger than the event's list goes round the list again,
                   so every car in it races before any races twice (instead of random repeats) */
                if (remaining == 0 && gt4_grid_on()) {
                    for (s32 j = 0; j < n; j++) {
                        used[j] = SPEC_DATABASE__IsDisabledCar(SPEC_DATABASE__RaceSpec__getEnemyCode(spec, j));
                        if (used[j] == 0) remaining++;
                    }
                }
                if (remaining != 0) {
                    while (used[idx] != 0) {
                        idx = (idx + 1) % n;
                    }
                    used[idx] = 1;
                    remaining--;
                }
                SPEC_DATABASE__RaceSpec__getEnemy(spec, idx, p);
                e = next(e);
            }
        }
        func_0040AA48(info, RaceInformation__random);
    }
}
