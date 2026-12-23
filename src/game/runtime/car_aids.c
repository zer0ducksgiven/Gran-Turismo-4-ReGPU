/* The driving aids option (gt4.ini's driving_aids: 1 TCS only, 2 none) in the garage's cars themselves, so that each
 * car's Driving Aids page says what a race has, and can still be set for that car alone.
 *
 * A car is given the option's aids when it is made, and one owned already when it is next driven (or at once, for the one
 * you are in). Its garage record keeps which option it was given, in 19 bits GT4 has no use for, with the save: a car is
 * only changed again when the option has been, not each time the game starts. Back at "original" (0) it gets GT4's own.
 *
 * The garage: 1000 records of 0x20 bytes at +8 (the car's id, then a word of flags and bits); the car you are in is whole
 * at +0x7D08, its record's number at +0x81C8. A car has three setup sheets of 0x178 bytes: TCS at +0x15E, ASM's
 * two pairs at +0x15F to +0x162 (func_0043EA30, func_0043EA58, func_0043EAA0). */
#include "../include/race_options.h"

typedef unsigned char u8;
typedef int s32;
typedef long long s64;
typedef unsigned long long u64;

void *func_0043DC20(void *car);          /* an empty car */
s32 func_00440EC8(void *car, s64 id);    /* as the dealer has it */

enum { kSheets = 3, kSheet = 0x178, kTcs = 0x15E, kAsm = 0x15F, kAsmBytes = 4 };
#define SHIFT 45
#define SIGNED_BY 0x1A5C3ull /* 17 bits; the other 2 are the option */

static int given(const u64 *record)
{
    const u64 bits = record[1] >> SHIFT;
    return bits >> 2 == SIGNED_BY ? (int)(bits & 3) : 0;
}

/* The car of that garage record gets the option's aids, unless it has been given them before */
void gt4_car_aids(void *garage_record, void *car, int made)
{
    static _Alignas(16) u8 plain[0x600]; /* the car as new, for its own ASM and TCS */
    u64 *record = garage_record;
    const int want = gt4_driving_aids();
    s32 i, k;
    if (made)
        record[1] &= (1ull << SHIFT) - 1;
    if (want == given(record))
        return;
    func_0043DC20(plain);
    if (!func_00440EC8(plain, (s64)record[0]))
        return;
    for (i = 0; i < kSheets; i++) {
        u8 *sheet = (u8 *)car + i * kSheet;
        const u8 *own = plain + i * kSheet;
        sheet[kTcs] = want == 2 ? 0 : own[kTcs];
        for (k = 0; k < kAsmBytes; k++)
            sheet[kAsm + k] = want ? 0 : own[kAsm + k];
    }
    record[1] = (record[1] & ((1ull << SHIFT) - 1)) | (SIGNED_BY << 2 | (u64)want) << SHIFT;
    gt4_dbg("driving aids: car %d of the garage given option %d (ASM %d, TCS %d)", (int)(record[0] & 0xFFFFFFFF), want,
            ((u8 *)car)[kAsm], ((u8 *)car)[kTcs]);
}

/* The car you are in: a save has loaded, or the option was changed in the game */
void gt4_car_aids_riding(void *game)
{
    char *garage = (char *)game + 0x348 + 0xB8E8;
    const s32 index = *(s32 *)(garage + 0x81C8);
    if (!game || index < 0 || index >= 1000 || !(*(s32 *)(garage + 8 + index * 0x20 + 8) & 1))
        return;
    gt4_car_aids(garage + 8 + index * 0x20, garage + 0x7D08, 0);
}
