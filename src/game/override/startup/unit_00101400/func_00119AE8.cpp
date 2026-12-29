#include "types.h"
#include "grid_ext.h"

struct E { s64 key; s32 id; s32 val; };
struct Elem { char pad[0x178]; s32 f178; char pad2[4]; s32 f180; };
struct Obj { char pad[0x170]; s32 f170; s32 f174; s32 f178; };

extern "C" s32 D_00622F4C;
extern "C" Elem *func_003EEC70(void *arg0, s32 arg1);
extern "C" void func_003EF348(void *arg0, char *arg1);
extern "C" void func_003EF388(void *arg0);
extern "C" s32 func_00444440(void *arg0, s64 arg1); /* 0: there is no such car */
extern "C" void func_00445880(void *arg0, s32 arg1);

extern "C" s64 func_004454C8(void *arg0);
extern "C" s32 SPEC_DATABASE__RaceSpec__getEnemyCount(void *arg0); /* reads the event's list the first time */
extern "C" s64 SPEC_DATABASE__RaceSpec__getEnemyCode(void *arg0, s32 i);
extern "C" s32 SPEC_DATABASE__RaceSpec__getEnemy(void *arg0, s32 i, void *car);
extern "C" s32 SPEC_DATABASE__IsDisabledCar(u64 code);
extern "C" void gt4_dbg(const char *, ...);

/* GT4 port: grid > 6 cars. The memory card's series block holds six drivers (the player and five rivals);
 * func_00119BD8 has those past the sixth kept beside the card (src/hal/champ_grid.cpp), and they come back
 * here with their cars and points: as many as a race may hold now. Without them the series goes on with six. */
static s32 g_drivers;
extern "C" int gt4_champ_resumed(void) { return g_drivers; }

/* GT4 port: a rival whose car went with a mod (its row was the mod's) gets one of the event's own list that
 * isn't in the field yet, or any of them when all are; the points stay the driver's. GT4 raced without a car
 * there. */
static void other_car(void *info, s32 at) {
    s32 n = SPEC_DATABASE__RaceSpec__getEnemyCount(info), best = -1;
    for (s32 k = 0; k < n; k++) {
        s32 e = (at + k) % n, j;
        s64 code = SPEC_DATABASE__RaceSpec__getEnemyCode(info, e);
        if (SPEC_DATABASE__IsDisabledCar(code)) continue;
        if (best < 0) best = e;
        for (j = 1; j < g_drivers && func_004454C8(func_003EEC70(info, j)) != code; j++) {}
        if (j == g_drivers) { best = e; break; }
    }
    if (best >= 0) SPEC_DATABASE__RaceSpec__getEnemy(info, best, func_003EEC70(info, at));
}

extern "C" void func_00119AE8(void *arg0) {
    s32 base = D_00622F4C;
    s32 i = 0;
    s32 gone = 0;
    u8 lost[GT4_GRID_MAX];
    u8 *a2 = (u8 *)base + 0x38BF8;
    E *p = (E *)((char *)base + 0x38C28);
    ((Obj *)arg0)->f170 = a2[0x29];
    ((Obj *)arg0)->f174 = a2[0x2A];
    func_003EF348(arg0, (char *)base + 0x38C00);
    func_003EF388(arg0);
    g_drivers = 6 + gt4_champ_kept(a2, gt4_champ_slots - 6);
    for (i = 0; i < g_drivers; i++) {
        Elem *s0 = func_003EEC70(arg0, i);
        Gt4ChampDriver d;
        if (i < 6) d.car = p[i].key, d.paint = p[i].id, d.points = p[i].val;
        else gt4_champ_driver(i - 6, &d);
        lost[i] = 0;
        if (i == 0) {
            s0->f180 = 1;
        } else {
            lost[i] = !func_00444440(s0, d.car);
            gone += lost[i];
            if (!lost[i]) func_00445880(s0, d.paint);
            s0->f180 = 0;
        }
        s0->f178 = d.points;
    }
    for (i = 1; i < g_drivers; i++)
        if (lost[i]) other_car(arg0, i);
    if (g_drivers > 6 || gone)
        gt4_dbg("championship: goes on with %d drivers, %d of them in another car (theirs is gone)", g_drivers, gone);
    ((Obj *)arg0)->f178 = 1;
}
