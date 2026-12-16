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

/* The save's race records (game +0x13E28): a word per race, bits 0-3 what it was (0: never run), 4-7 the best result as a
 * number that func_00431C60 has for its text. A championship has a row of its own, ending in 00 (the script's win()). */
s64 func_00447C50(const char *race);                  /* a race's id, -1 without a row */
u32 *func_00430D20(void *records, const char *race);
s32 func_00431C60(const char *result);

static s32 race_won(const char *race)
{
    const u32 *record = func_00430D20(g_vc_game + 0x13E28, race);
    return record && (*record & 15) != 0 && (s32)(*record >> 4 & 15) == func_00431C60("1");
}

int gt4_vspec_event_won(const char *event)
{
    char race[64];
    s32 n = 0, i;
    if (!event || !g_vc_game)
        return 0;
    while (event[n] && n < 63)
        race[n] = event[n], n++;
    race[n] = 0;
    if (n < 3 || event[n])
        return 0;
    if (func_00447C50(race) != -1)
        return race_won(race);
    for (i = 1; i < 99; i++) {
        race[n - 2] = (char)('0' + i / 10);
        race[n - 1] = (char)('0' + i % 10);
        if (func_00447C50(race) == -1)
            break;
        if (!race_won(race))
            return 0;
    }
    return i > 1;
}

/* The garage (its 1000 records of 0x20 bytes at +8): the car you are in is whole at +0x7D08, with the paint in each of its
 * three setup sheets (func_00441298), and its record's number at +0x81C8. A record has the paint too, bits 2 to 8 of the
 * word at +8, which the lists show and the car is made from when the save has no more of it. */
s32 func_00441298(void *car, s32 paint); /* 0: it has fewer paints */

const char *gt4_vspec_paint(const char *number)
{
    char *garage, *car;
    s32 paint = 0, index;
    if (!gt4_vspec_on() || !number || *number < '0' || *number > '9' || !g_vc_game)
        return "0";
    while (*number >= '0' && *number <= '9' && paint < 0x80)
        paint = paint * 10 + (*number++ - '0');
    garage = g_vc_game + 0x348 + 0xB8E8;
    car = garage + 0x7D08;
    index = *(s32 *)(garage + 0x81C8);
    if (*number || paint >= 0x80 || index < 0 || index >= 1000 || !(*(u32 *)(garage + 8 + index * 0x20 + 8) & 1) || !func_00441298(car, paint))
        return "0";
    {
        u32 *record = (u32 *)(garage + 8 + index * 0x20 + 8);
        *record = (*record & ~(0x7Fu << 2)) | (u32)paint << 2;
    }
    return "1";
}
