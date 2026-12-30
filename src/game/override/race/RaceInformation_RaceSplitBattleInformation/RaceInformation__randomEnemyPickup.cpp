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
extern "C" void func_00444190(void *);
extern "C" s32 func_00444690(void *, long long);
extern "C" void func_00445880(void *, s32);
extern "C" const char *func_00445350(void *);
extern "C" char *func_005A609C(char *, const char *);
/* GT4 port: grid > 6 cars: other cars like the event's own, for a grid bigger than its list (src/hal/rivals.cpp) */
static long long g_more[GT4_GRID_MAX];
static s32 more_rivals(void *spec, s32 n, void *mine, s32 want, unsigned seed) {
    static char have[GT4_GRID_MAX * 4][64], got[GT4_GRID_MAX][64];
    s32 record[96], k = 0;
    if (want > GT4_GRID_MAX) want = GT4_GRID_MAX;
    for (s32 j = 0; j < n && k < GT4_GRID_MAX * 4; j++) {
        func_00444190(record);
        if (!SPEC_DATABASE__RaceSpec__getEnemy(spec, j, record)) continue;
        const char *label = func_00445350(record);
        if (label && *label) func_005A609C(have[k++], label);
    }
    return k ? gt4_rivals(have[0], k, mine ? func_00445350(mine) : 0, 0, seed, want, got[0], g_more) : 0;
}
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
            s32 more = -1, taken = 0; /* the cars from outside the list (-1: not asked for yet) */
            for (i = count; i != 0; i--) {
                char *p = info->sub->tab[*e] + 0x20;
                s32 idx = (s32)(func_00578598(RaceInformation__random) * fn);
                /* GT4 port: grid > 6 cars: a grid bigger than the event's list goes round the list again,
                   so every car in it races before any races twice (instead of random repeats), and first
                   other cars like them, once each */
                if (remaining == 0 && gt4_grid_on() && more < 0) {
                    char *mine = info->sub->tab[0] ? info->sub->tab[0] + 0x20 : 0; /* the player's, unless it is one of these */
                    for (s32 j = 0; j < count; j++)
                        if (enemies[j] == 0) mine = 0;
                    more = more_rivals(spec, n, mine, i, (unsigned)idx + 1u);
                }
                bool other = false;
                while (remaining == 0 && taken < more && !other) {
                    const long long code = g_more[taken++];
                    other = !SPEC_DATABASE__IsDisabledCar(code) && func_00444690(p, code) != 0;
                    if (other) func_00445880(p, -1);
                }
                if (other) {
                    e = next(e);
                    continue;
                }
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
