/* Vspec: the tyres of a car in the garage (docs/VSPEC-PLAN.md, 25 and 26).
 *
 * Road cars come on N3 road tyres (GT4: S2 sports mediums, which are then in the tyre shop like the other sports tyres).
 * Rally cars, the race cars that have dirt tyres among their parts, come with their dirt and snow tyres in the garage.
 *
 * The change is made to the car as it is built, not to GENERIC_CAR or DEFAULT_PARTS: Arcade, the licences, the missions
 * and the opponents build their cars from the same rows and keep GT4's. A car that has been driven has its parts in the
 * save and is not built again. */
#include "../include/campaign.h"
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
        if (!gt4_vspec_feature("rally_tyres"))
            return;
        if (!gt4_vspec_tyre(kFront, (u32)*front, 0, 'l') || !gt4_vspec_tyre(kRear, (u32)*rear, 0, 'l'))
            return;
        for (type = kFront; type <= kRear; type++) {
            func_0043F368(car, type, kDirt);
            func_0043F368(car, type, kSnow);
        }
    } else {
        const u32 f = gt4_vspec_tyre(kFront, (u32)*front, 'e', 'c'), r = gt4_vspec_tyre(kRear, (u32)*rear, 'e', 'c');
        if (!f || !r || !gt4_vspec_feature("road_tyres"))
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

/* The prizes given (the script's main::game.present.getByRace): a bit per row of the list, 0x364 of them */
s32 func_00439DC8(void *present, s32 row);

int gt4_vspec_prize_given(int row)
{
    return g_vc_game && row >= 0 && row < 0x364 && func_00439DC8(g_vc_game + 0x348 + 0x38838, row) != 0;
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

/* A garage car's oil. A record has none: GT4 makes the lists' cars anew from its mileage, their oil as worn as that, so an oil
 * change never showed there (report 112). How much of the riding car's is used up (func_003437F0: 0 new, 1 worn out) is kept
 * in its record, in bits of the word at +0x18 that GT4 clears in a new one and never looks at (it has the lowest ten): 0 to 100
 * at bit 10 and a mark at bit 24. A car without the mark shows what its mileage says, as before. */
#define OIL_MARK 0xA6u
extern char g_vc_wear[] __asm__("_D_00620320");
float func_003437F0(void *wear);
float func_00350808(void *limits); /* the metres a worn out oil has */
void func_00343698(void *wear, float oil);

void gt4_oil_keep(char *garage) /* the riding car's, into its record */
{
    s32 index = *(s32 *)(garage + 0x81C8);
    u32 *word = (u32 *)(garage + 8 + index * 0x20 + 0x18);
    if (!gt4_vspec_on() || index < 0 || index >= 1000 || !(*(u32 *)(garage + 8 + index * 0x20 + 8) & 1))
        return;
    *word = (*word & 0x3FFu) | (u32)(func_003437F0(garage + 0x7D08 + 0x4A0) * 100.0f + 0.5f) << 10 | OIL_MARK << 24;
}

void gt4_oil_show(const char *record, char *car) /* a list's car, made from its record */
{
    u32 word = *(const u32 *)(record + 0x18), used = word >> 10 & 0x7F;
    if (gt4_vspec_on() && word >> 24 == OIL_MARK && used <= 100)
        func_00343698(car + 0x4A0, func_00350808(g_vc_wear) * (float)used / 100.0f);
}

/* Full Restoration at GT Auto: the car's wear (at +0x4A0: metres driven, then the engine's, the oil's, the dirt and the
 * body's) is as a new car's, its mileage with it. The record has the mileage too, at +0x14.
 * A car sells for a quarter of its price, less with every 10,000 km or so (func_00441128), so this costs a quarter of the price:
 * a car is never worth more for it than was paid. 10,000 Cr. at least. */
void func_003434A8(void *wear, u32 metres);
void func_003438A0(void *wear, float dirt);
void func_00343658(void *wear); /* a new engine */
void func_00343928(void *wear); /* new oil */
void func_00343A58(void *wear); /* a new body */
s32 func_00441128(void *car);
void gt4_gearbox_renew(void); /* gearbox.c */

const char *gt4_vspec_restore(const char *what)
{
    static char text[16];
    char *garage, *car, *wear;
    s32 index, i, price;
    u32 driven;
    if (!gt4_vspec_on() || !g_vc_game)
        return "0";
    garage = g_vc_game + 0x348 + 0xB8E8;
    car = garage + 0x7D08;
    wear = car + 0x4A0;
    index = *(s32 *)(garage + 0x81C8);
    if (index < 0 || index >= 1000 || !(*(u32 *)(garage + 8 + index * 0x20 + 8) & 1))
        return "0";
    driven = *(u32 *)wear;
    if (*what == 'd') {
        func_003434A8(wear, 0);
        func_00343658(wear);
        func_00343928(wear);
        func_00343A58(wear);
        func_003438A0(wear, 0.0f);
        gt4_gearbox_renew(); /* (Rygar Edition's clutch) */
        *(u32 *)(garage + 8 + index * 0x20 + 0x14) = 0;
        return "1";
    }
    if (driven < 100000) /* 100 km at most */
        return "0";
    *(u32 *)wear = 0; /* the price without the mileage */
    price = func_00441128(car) / 4;
    *(u32 *)wear = driven;
    if (price < 10000)
        price = 10000;
    for (i = sizeof text - 1, text[i] = 0; price > 0 && i > 0; price /= 10)
        text[--i] = (char)('0' + price % 10);
    return text + i;
}

/* Sales at the showrooms: every week of the calendar three makers sell their cars for a fifth less, and each has its turn every
 * ten weeks. MCarData::GetPrice is where the showroom, its window and the payment all have the price from; the used car lots and
 * what a car sells for are not from there. Three makers that are far apart are next to each other here. */
s32 func_00448738(const char *label, s32 *country, s32 *maker);
const char *func_00448DF0(s32 maker);
s32 func_004487D8(const char *label, s32 *info); /* the car's row of GENERIC_CAR */
s32 func_00448868(s32 *info);                    /* its price */
s32 func_0042F530(void *calendar); /* weeks since the first day */

static const char *const g_vc_sales[30][2] = {
    { "nissan", "Nissan" }, { "volkswagen", "Volkswagen" }, { "dodge", "Dodge" }, { "honda", "Honda" }, { "alfaromeo", "Alfa Romeo" }, { "volvo", "Volvo" },
    { "mazda", "Mazda" }, { "bmw", "BMW" }, { "tvr", "TVR" }, { "toyota", "Toyota" }, { "peugeot", "Peugeot" }, { "chevrolet", "Chevrolet" },
    { "subaru", "Subaru" }, { "audi", "Audi" }, { "lotus", "Lotus" }, { "mitsubishi", "Mitsubishi" }, { "renault", "Renault" }, { "ford", "Ford" },
    { "suzuki", "Suzuki" }, { "mercedes", "Mercedes-Benz" }, { "hyundai", "Hyundai" }, { "lexus", "Lexus" }, { "fiat", "Fiat" }, { "chrysler", "Chrysler" },
    { "daihatsu", "Daihatsu" }, { "opel", "Opel" }, { "jaguar", "Jaguar" }, { "acura", "Acura" }, { "citroen", "Citroen" }, { "pontiac", "Pontiac" } };

static s32 vc_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static s32 vc_week_sale(void) /* the first of this week's three */
{
    const s32 week = func_0042F530(g_vc_game + 0x568);
    return week < 0 ? 0 : week % 10 * 3;
}
static s32 vc_on_sale(const char *maker)
{
    const s32 first = vc_week_sale();
    return maker && (vc_same(maker, g_vc_sales[first][0]) || vc_same(maker, g_vc_sales[first + 1][0]) || vc_same(maker, g_vc_sales[first + 2][0]));
}
int gt4_vspec_xp_discount(const char *label, const char *maker); /* driver levels' discounts, percent (src/hal/vspec_xp.cpp) */
int gt4_vspec_sale_price(const char *label, int price)
{
    s32 country = 0, maker = 0, off;
    const char *key;
    if (!gt4_vspec_on() || !g_vc_game || !label || price <= 0 || !func_00448738(label, &country, &maker))
        return price;
    if (gt4_campaign_price(label, -1) >= 0) /* a price the campaign set is the price: no sale or discount on it */
        return price;
    key = func_00448DF0(maker);
    if (gt4_vspec_feature("sales") && vc_on_sale(key))
        price -= price / 5;
    off = gt4_vspec_xp_discount(label, key);
    if (off > 0)
        price -= (s32)((long long)price * off / 100);
    return price;
}
int gt4_vspec_car_price(const char *label) /* a car's own price (no sale), 0 when not known */
{
    s32 info[8];
    return label && func_004487D8(label, info) ? func_00448868(info) : 0;
}
s32 func_004489A0(void *info, s32 bit); /* a GENERIC_CAR flag (bit 0: not for sale, MCarData::NotForSell) */
int gt4_vspec_car_not_for_sale(const char *label) /* GT4 has it as not for sale */
{
    s32 info[8];
    return label && func_004487D8(label, info) && func_004489A0(info, 0);
}
int gt4_vspec_car_for_sale(const char *label) /* a showroom sells it */
{
    s32 info[8];
    return label && func_004487D8(label, info) && !func_004489A0(info, 0) && func_00448868(info) > 0;
}
void func_00448200(const char *label, char *to); /* a car's name (MCarData::GetCarName's), into a buffer seeded as below */
extern char D_0068E818[];
const char *gt4_vspec_label_name(const char *label) /* a car's name as the game prints it, "" when not known */
{
    static char buf[256];
    s32 i;
    if (!label || !*label || func_00448738(label, &i, &i) == 0)
        return "";
    for (i = 0; i < 256; i++)
        buf[i] = i < 12 ? D_0068E818[i] : 0;
    func_00448200(label, buf);
    buf[255] = 0;
    return buf;
}
const char *gt4_vspec_car_maker(const char *label) /* its maker's key, "" when not known */
{
    s32 country = 0, maker = 0;
    const char *key;
    if (!label || !*label || !func_00448738(label, &country, &maker))
        return "";
    key = func_00448DF0(maker);
    return key ? key : "";
}
const char *gt4_vspec_sale(const char *text)
{
    s32 country = 0, maker = 0, i, at = 0;
    if (!gt4_vspec_on() || !g_vc_game)
        return "";
    if (!*text) {
        static char names[96];
        for (i = 0; i < 3; i++) {
            const char *c = i == 0 ? "" : i == 1 ? ", " : " and ";
            while (*c)
                names[at++] = *c++;
            for (c = g_vc_sales[vc_week_sale() + i][1]; *c;)
                names[at++] = *c++;
        }
        names[at] = 0;
        return names;
    }
    if (vc_on_sale(text))
        return "1";
    if (gt4_campaign_price(text, -1) >= 0)
        return "";
    if (func_00448738(text, &country, &maker) && (vc_on_sale(func_00448DF0(maker)) || gt4_vspec_xp_discount(text, func_00448DF0(maker)) > 0)) {
        static char was[32];
        s32 info[8], price, digits = 0;
        if (!func_004487D8(text, info))
            return "";
        if ((price = func_00448868(info)) <= 0) /* (an earned prize car GT4 has no price for) */
            price = gt4_vspec_prize_price(text);
        if ((price = gt4_campaign_price(text, price)) <= 0) /* (a campaign's own price) */
            return "";
        was[i = sizeof was - 1] = 0;
        was[--i] = ')';
        for (; price > 0; price /= 10) {
            if (digits && digits % 3 == 0)
                was[--i] = ',';
            was[--i] = (char)('0' + price % 10);
            digits++;
        }
        for (at = 6; at--;)
            was[--i] = " (was "[at];
        return was + i;
    }
    return "";
}

/* The garage opened from an event's page shows the cars that event takes (EventGarage in src/hal/vspec_script.cpp finds them
 * with the game's own rules). The garage's list and its menus of countries and makers go through the cars with this. */
int func_00435958(void *cars, int i); /* the next place with a car after i, 1000 past the last */
static u8 g_vc_shown[1000];
static s32 g_vc_only;

int gt4_vspec_next_car(void *cars, int i)
{
    do
        i = func_00435958(cars, i);
    while (g_vc_only && i >= 0 && i < 1000 && !g_vc_shown[i]);
    return i;
}
const char *gt4_vspec_eligible(const char *what)
{
    static char text[8];
    s32 i, n = 0, at = sizeof text - 1;
    if (*what >= '0' && *what <= '9') {
        while (*what >= '0' && *what <= '9' && n < 1000)
            n = n * 10 + (*what++ - '0');
        if (n < 1000)
            g_vc_shown[n] = 1;
        return "";
    }
    g_vc_only = what[0] == 's' && what[1] == 'h';
    if (!g_vc_only) {
        for (i = 0; i < 1000; i++)
            g_vc_shown[i] = 0;
        return "";
    }
    for (i = 0; i < 1000; i++)
        n += g_vc_shown[i];
    if (n == 0)
        g_vc_only = 0;
    text[at] = 0;
    do
        text[--at] = (char)('0' + n % 10);
    while (n /= 10);
    return text + at;
}
