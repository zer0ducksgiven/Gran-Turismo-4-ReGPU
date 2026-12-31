/* GT Mode co-op: may the car this player drives enter the other player's event? The checks the menu script makes
   before its own events (share/regulation.ad, getViolatedRegulatoin), on the race's row and the current car's
   record, in the script's order. No licence is asked for: the invitation stands in for it. */

#define U8(p, o) (*(unsigned char *)((char *)(p) + (o)))
#define S16(p, o) (*(short *)((char *)(p) + (o)))
#define I32(p, o) (*(int *)((char *)(p) + (o)))

typedef long long s64;

extern char *D_00622F4C; /* the save's contents; +0xBC30 the garage, its +0x7D08 the current car, +0x81C8 which it is */
extern char D_006235A8[];
extern void cr_race_init(void *race) __asm__("_func_00446F90");
extern int cr_race_load(void *race, const char *label) __asm__("_func_00447188");
extern int cr_race_course(void *race, const char *label) __asm__("_func_004471E0");
extern s64 cr_race_course_id(void *race) __asm__("_SPEC_DATABASE__RaceSpec__getCourseCode");
extern int cr_course_row(s64 id, void *row) __asm__("_func_00447F48"); /* +0x10 0 dry, 1 wet, 2 dirt, 3 snow */
extern int cr_race_cars(void *race, s64 *ids) __asm__("_func_00448CD0"); /* up to 60, the rest -1 */
extern char *cr_car_spec(void *record) __asm__("_func_00441248");
extern s64 cr_car_id(void *spec) __asm__("_func_004454C0");
extern int cr_car_row(s64 id, void *row) __asm__("_func_00448820");
extern const char *cr_label(void *db, s64 id) __asm__("_func_00443E60");
extern int cr_drive_known(void *spec) __asm__("_func_00445EB0");
extern int cr_drive_type(void *spec) __asm__("_SPEC_DATABASE__CarEquipments__getDriveTrainType");
extern const char *cr_drive_name(int type) __asm__("_func_00145F58");
extern int cr_supercharged(void *record) __asm__("_func_0013F528");
extern int cr_turbo(void *spec) __asm__("_func_00445650");
extern const char *cr_category(void *row) __asm__("_func_00448928");
extern int cr_row_flag(void *row, int bit) __asm__("_func_004489A0");
extern int cr_has_parts(void *record, int kind, int which) __asm__("_func_0043F3A8");
extern void cr_figures(void *car) __asm__("_func_00146648"); /* of a car object: +0x14 the record; +0x174 weight, +0x178 power x 100 */
extern int cr_price(void *record) __asm__("_func_004411F0");
extern int cr_length(void *spec) __asm__("_func_00445D90");
extern const char *cr_country(int which) __asm__("_func_00448E50");
#include "coop_fmt.h"

/* The event of an invitation (course: the track picked for it, "" its own): 0 when this game has it and its tracks, else why not. n rounds of a championship */
const char *gt4_coop_event_known(const char *label, const char *course, int n) {
    char race[0x100] __attribute__((aligned(16))), row[0x40] __attribute__((aligned(16))), round[40];
    int i, k, len = 0;
    while (label[len] && len < 39) round[len] = label[len], len++;
    round[len] = 0;
    for (i = n ? 1 : 0; i <= n; i++) {
        if (n) round[len - 2] = (char)('0' + i / 10), round[len - 1] = (char)('0' + i % 10);
        for (k = 0; k < (int)sizeof race; k++) race[k] = 0;
        for (k = 0; k < (int)sizeof row; k++) row[k] = 0;
        cr_race_init(race);
        cr_race_load(race, round);
        if (*(s64 *)(race + 0x98) == -1) return "This Game Does Not Have the Event";
        if (*course) cr_race_course(race, course);
        if (!cr_course_row(cr_race_course_id(race), row)) return "This Game Does Not Have the Track";
    }
    return 0;
}

/* A car's set-up that came from the other copy, before the game takes it: 34 rows of the car tables, each number's high
   word its table, then the settings. Every row must be one this game has, in the table its place is for. */
extern int cr_exists(void *db, s64 id) __asm__("_SPEC_DATABASE__DatabaseStorage__IsExistID");
extern int cr_colours(void *spec) __asm__("_func_00445808");
extern void cr_stock(void *spec, s64 car) __asm__("_func_00444440"); /* the car as it leaves the factory */
extern void gt4_dbg(const char *, ...);
int gt4_coop_spec_good(void *spec, int kind) {
    /* the table each place's part is from (func_004468F8) */
    static const signed char table[34] = {0, 0x26, 0x2A, 0, 1, 2, 6, 0xC, 0xA, 0xB, 3, 0x18, 0x19, 0x1A, 9, 8, 7,
                                          0xF, 0x10, 0x11, 0x12, 0xD, 0xE, 0x16, 0x15, 0x17, 0x14, 0x13, 4, 5, 0x1D, 0x1B, 0x1E, 0x1C};
    long long stock[0x180 / 8] __attribute__((aligned(16)));
    int i, made = 0;
    if (kind & ~0xFFFF) return 0;
    for (i = 0; i < 34; i++) {
        const s64 id = ((const s64 *)spec)[i];
        const int t = (int)(id >> 32);
        if (id == -1) {
            if (i == 0 || i == 2 || i == 4 || i == 5) return 0; /* the car, its paint, its body... are always there */
            continue;
        }
        if (i == 3) continue; /* the paint's number and flags, below */
        if (t != table[i]) return 0;
        if (!cr_exists(D_006235A8, id)) {
            /* a part from Z-tune, in a game without it: its owner's copy drives the car, so here it may be the stock one */
            if (i == 0 || i == 2 || !cr_exists(D_006235A8, *(const s64 *)spec)) return 0;
            if (!made) {
                int k;
                for (k = 0; k < (int)(sizeof stock / 8); k++) stock[k] = -1;
                cr_stock(stock, *(const s64 *)spec);
                made = 1;
            }
            if (stock[i] != -1 && ((int)(stock[i] >> 32) != t || !cr_exists(D_006235A8, stock[i]))) return 0;
            if (stock[i] == -1 && (i == 4 || i == 5)) return 0;
            gt4_dbg("co-op: a part this game does not have (place %d): the car's own instead", i);
            ((s64 *)spec)[i] = stock[i];
        }
    }
    return ((const unsigned char *)spec)[0x18] < cr_colours((void *)spec);
}

static int same(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static int tyres(void *car, int limit) {
    if (limit >= 11) return cr_has_parts(car, 25, limit); /* dirt, snow */
    for (; limit >= 0; limit--)
        if (cr_has_parts(car, 25, limit)) return 1;
    return 0;
}

static int race_fits(const char *label, const char *course, char *why, int n);
/* 1 it may; else 0 and why not, in a few words. `course` is the track picked for the race ("" its own) */
int gt4_coop_car_fits(const char *label, const char *course, char *why, int n) {
    extern int gt4_envflag(const char *);
    char round[40];
    int len = 0, i, rounds;
    if (gt4_envflag("GT4_COOP_ANYCAR")) return 1; /* test runs */
    while (label[len] && len < 39) round[len] = label[len], len++;
    round[len] = 0;
    rounds = len > 5 && round[len - 5] == '_' && round[len - 1] == '0' && round[len - 2] == '0' ? (round[len - 4] - '0') * 10 + round[len - 3] - '0' : 0;
    if (!rounds) return race_fits(label, course, why, n);
    for (i = 1; i <= rounds; i++) { /* a championship: every round, each with its track */
        round[len - 2] = (char)('0' + i / 10), round[len - 1] = (char)('0' + i % 10);
        if (!race_fits(round, course, why, n)) return 0;
    }
    return 1;
}

static int race_fits(const char *label, const char *course, char *why, int n) {
    static const char *const drive[] = {"", "FR", "FF", "4WD", "MR", "RR"};
    static const char *const country[] = {"", "JP", "US", "GB", "IT", "FR", "DE"};
    static const char *const land[] = {"", "Japanese", "American", "British", "Italian", "French", "German", "European"};
    static const char *const europe[] = {"DE", "BE", "SE", "FR", "IT", "GB", "NL", "ES"};
    char race[0x100] __attribute__((aligned(16))), row[0x60] __attribute__((aligned(16)));
    char car[0x190] __attribute__((aligned(16)));
    char *garage = D_00622F4C + 0xBC30, *record = garage + 0x7D08, *spec;
    char where[0x40] __attribute__((aligned(16)));
    s64 ids[64], id;
    int v, i, low, high;

#define NO(...) return snprintf(why, (unsigned)n, __VA_ARGS__), 0
    if (I32(garage, 0x81C8) < 0) NO("you need a car");
    for (i = 0; i < (int)sizeof race; i++) race[i] = 0;
    cr_race_init(race);
    cr_race_load(race, label); /* (its answer is about the course as well) */
    if (*(s64 *)(race + 0x98) == -1) NO("this game does not have the event");
    for (i = 0; i < (int)sizeof row; i++) row[i] = 0;
    spec = cr_car_spec(record);
    id = cr_car_id(spec);
    cr_car_row(id, row);

    v = U8(race, 0x46);
    if (v >= 1 && v <= 5 && !(cr_drive_known(spec) && same(cr_drive_name(cr_drive_type(spec)), drive[v])))
        NO("%s cars only", drive[v]);
    v = U8(race, 0x48);
    if (v == 1 && (cr_supercharged(record) || cr_turbo(spec))) NO("cars without a turbo or supercharger only");
    if (v == 2 && !cr_turbo(spec)) NO("turbo cars only");
    if (v == 3 && !cr_supercharged(record)) NO("supercharged cars only");
    v = U8(race, 0x49);
    if (v == 1 && !same(cr_category(row), "NORMAL")) NO("production cars only");
    if (v == 2 && !same(cr_category(row), "RACING")) NO("racing cars only");
    if (v == 3 && !cr_row_flag(row, 4)) NO("open cars only");
    if (*course) cr_race_course(race, course);
    for (i = 0; i < (int)sizeof where; i++) where[i] = 0;
    if (cr_course_row(cr_race_course_id(race), where)) { /* the track's own need comes first (getLimitedTire) */
        if (U8(where, 0x10) == 2 && !tyres(record, 11)) NO("it needs dirt tyres");
        if (U8(where, 0x10) == 3 && !tyres(record, 12)) NO("it needs snow tyres");
    }
    v = U8(race, 0x4A);
    if (v == 1 && !tyres(record, 2)) NO("it needs normal tyres");
    if (v == 2 && !tyres(record, 5)) NO("it needs sports tyres or lower");
    if (v == 3 && !tyres(record, 11)) NO("it needs dirt tyres");
    if (v == 4 && !tyres(record, 12)) NO("it needs snow tyres");
    if (U8(race, 0x92) || U8(race, 0x94)) {
        for (i = 0; i < (int)sizeof car; i++) car[i] = 0;
        *(char **)(car + 0x14) = record;
        cr_figures(car);
        v = U8(race, 0x92) * 10; /* (a minimum) */
        if (v && v > (int)(I32(car, 0x178) / 100.0f + 0.5f)) NO("it needs %d HP or more", v);
        v = U8(race, 0x94) * 10;
        if (v && v < I32(car, 0x174)) NO("it may weigh %d kg at most", v);
    }
    v = U8(race, 0x93) * 10000;
    if (v && v > cr_price(record)) NO("it must be worth %d Cr. or more", v);
    v = U8(race, 0x95) * 100;
    if (v && v < cr_length(spec)) NO("it may be %d mm long at most", v);
    v = U8(race, 0x96);
    if (v >= 1 && v <= 7) {
        const char *own = cr_country(U8(row, 0xE));
        int ok = v < 7 && same(own, country[v]);
        for (i = 0; v == 7 && i < 8; i++) ok |= same(own, europe[i]);
        if (!ok) NO("%s cars only", land[v]);
    }
    low = S16(race, 0x38), high = S16(race, 0x3A);
    if (low > 0 || high > 0) {
        v = S16(row, 0xC);
        if (v < low || high < v) NO("cars from %d to %d only", low, high);
    }
    for (i = 0; i < 64; i++) ids[i] = -1;
    if (cr_race_cars(race, ids)) {
        const char *own = cr_label(D_006235A8, id);
        int any = 0, found = 0;
        for (i = 0; i < 60; i++)
            if (ids[i] != -1) any = 1, found |= same(own, cr_label(D_006235A8, ids[i]));
        if (any && !found) NO("it is for certain models only");
    }
#undef NO
    return 1;
}
