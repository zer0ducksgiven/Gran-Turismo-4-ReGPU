/* Vspec: the tyres of a car in the garage (docs/VSPEC-PLAN.md, 25 and 26).
 *
 * Road cars come on N3 road tyres (GT4: S2 sports mediums, which are then in the tyre shop like the other sports tyres).
 * Rally cars, the race cars that have dirt tyres among their parts, come with their dirt and snow tyres in the garage.
 *
 * The change is made to the car as it is built, not to GENERIC_CAR or DEFAULT_PARTS: Arcade, the licences, the missions
 * and the opponents build their cars from the same rows and keep GT4's. A car that has been driven has its parts in the
 * save and is not built again. */
#include "../include/vspec.h"

typedef unsigned char u8;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;

s32 func_0043F270(void *self, s32 type);             /* a part type's first bit among the parts a car has */
void func_0043F368(void *self, s32 type, s32 stage); /* the car has that part */
s32 func_00448820(s64 id, void *info);               /* the car's row of GENERIC_CAR */

enum { kFront = 25, kRear = 26, kSports = 4, kRoad = 2, kDirt = 11, kSnow = 12 };

void gt4_vspec_new_car(void *car, long long id)
{
    s64 info[3];
    s64 *front = (s64 *)((char *)car + 8 + 0x60), *rear = (s64 *)((char *)car + 8 + 0x68);
    s32 type, i;

    if (!gt4_vspec_on() || (s32)(id >> 32) != 0 || !func_00448820(id, info))
        return;
    if (((u8 *)info)[0x11] == 1) { /* a race car */
        if (!gt4_vspec_tyre(kFront, (u32)*front, 0, 'l') || !gt4_vspec_tyre(kRear, (u32)*rear, 0, 'l'))
            return;
        for (type = kFront; type <= kRear; type++) {
            func_0043F368(car, type, kDirt);
            func_0043F368(car, type, kSnow);
        }
    } else {
        const u32 f = gt4_vspec_tyre(kFront, (u32)*front, 'e', 'c'), r = gt4_vspec_tyre(kRear, (u32)*rear, 'e', 'c');
        if (!f || !r)
            return;
        for (i = 0; i < 3; i++) { /* the three setups */
            *(s64 *)((char *)front + i * 0x178) = (s64)kFront << 32 | f;
            *(s64 *)((char *)rear + i * 0x178) = (s64)kRear << 32 | r;
        }
        for (type = kFront; type <= kRear; type++) {
            const s32 bit = func_0043F270(car, type) + kSports;
            ((u8 *)car)[0x494 + (bit >> 3)] &= (u8)~(1 << (bit & 7));
            func_0043F368(car, type, kRoad);
        }
    }
}

/* A car's label to its row's id (func_004489B0), and the garage (func_004351A8): 1000 records of the car's id and flags,
 * bit 0 taken. The number goes to a script, which puts it after the car's name in the showrooms. */
s64 func_00443E00(void *database, const char *label, s32 table);
extern char g_vc_database[] __asm__("_D_006235A8");
extern char *g_vc_game __asm__("_D_00622F4C");

const char *gt4_vspec_owned(const char *label)
{
    const char *garage;
    s32 i, count = 0;
    s64 id;
    if (!gt4_vspec_on() || !label || !g_vc_game || (id = func_00443E00(g_vc_database, label, 0)) == -1)
        return "";
    garage = g_vc_game + 0x348 + 0xB8E8 + 8;
    for (i = 0; i < 1000; i++)
        count += (*(const s32 *)(garage + i * 0x20 + 8) & 1) && *(const s64 *)(garage + i * 0x20) == id;
    return gt4_vspec_owned_text(count);
}
