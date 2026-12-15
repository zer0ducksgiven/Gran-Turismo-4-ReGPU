/* A test (GT4_PART_TEST=1, run once from the menus): fits every part the tuning shop has for every car, the way
   the shop does it (func_00440B50), and looks at what comes of it: the part's id whole in the set-up, a power
   that can be, a set-up the co-op check takes, and a part damaged as builds up to 0.7.0 did mended again. */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define S64(p, o) (*(long long *)((char *)(p) + (o)))

typedef long long s64;

extern char D_006235A8[];
extern void gt4_dbg(const char *, ...);
extern int pt_car(void *record, s64 id) __asm__("_func_00440EC8");
extern char *pt_spec(void *record) __asm__("_func_00441248");
extern int pt_list(void *list, s64 car) __asm__("_func_00449E10");
extern void pt_list_free(void *list) __asm__("_func_0044A2A8");
extern s64 pt_parts(void *list) __asm__("_func_00449F58");
extern s64 pt_part(void *list, int i) __asm__("_func_00449F68");
extern void pt_fit(void *record, s64 id, void *row) __asm__("_func_00440B50");
extern int pt_show(void *car) __asm__("_ShowRoomCar__structor_0");
extern void pt_show_end(void *car, int how) __asm__("_ShowRoomCar__structor_1");
extern void pt_show_set(void *car, void *spec, void *state) __asm__("_func_00364868");
extern float pt_power(void *car, int *rpm) __asm__("_func_00364E78");
extern const char *pt_label(void *db, s64 id) __asm__("_func_00443E60");
extern s64 pt_wheel(const char *label) __asm__("_func_004409D8");
extern s64 pt_wing(const char *label) __asm__("_func_00440B18");
extern int gt4_coop_spec_good(const void *spec, int kind);

static float power(char *record) {
    int car[8], rpm[4];
    float ps;
    pt_show(car);
    pt_show_set(car, pt_spec(record), record + 0x4A0);
    ps = pt_power(car, rpm);
    pt_show_end(car, 2);
    return ps;
}

static void copy(char *to, const char *from, int n) { while (n--) *to++ = *from++; }

void gt4_part_test(void) {
    /* where a part of each kind is in the set-up; 31 has no id */
    static const short at[32] = {0, 0x20, 0x28, 0x50, 0xE0, 0xE8, 0x30, 0x80, 0x78, 0x70, 0x40, 0x48, 0x38, 0xA8, 0xB0, 0x88, 0x90,
                                 0x98, 0xA0, 0xD8, 0xD0, 0xC0, 0xB8, 0xC8, 0x58, 0x60, 0x68, 0xF8, 0x108, 0xF0, 0x100, 0};
    static int tried[32], cut[32], wild[32], refused[32], unmended[32];
    static float most[32];
    static char record[0x500] __attribute__((aligned(16))), fitted[0x500] __attribute__((aligned(16))), hurt[0x500] __attribute__((aligned(16)));
    static char row[0x400] __attribute__((aligned(16)));
    char *table = *(char **)(*(char **)(D_006235A8 + 0x134));
    const int cars = I32(table, 8);
    s64 list[4];
    int i, k, j, stock_refused = 0;
    list[0] = -2, list[1] = list[2] = 0;
    for (i = 0; i < cars; i++) {
        const s64 id = (unsigned)I32(table, 0x10 + i * 8);
        float stock;
        int n;
        if (!pt_car(record, id)) continue;
        if (!gt4_coop_spec_good(pt_spec(record), 0)) {
            stock_refused++;
            gt4_dbg("part test: car %d is refused as it is sold", (int)id);
        }
        stock = power(record);
        if (!pt_list(list, id)) continue;
        n = (int)pt_parts(list);
        for (k = 0; k < n; k++) {
            const s64 part = pt_part(list, k);
            const int kind = (int)(part >> 32);
            float ps;
            char *spec;
            if (kind <= 0 || kind > 30) continue;
            copy(fitted, record, sizeof record);
            pt_fit(fitted, part, row);
            spec = pt_spec(fitted);
            tried[kind]++;
            if (S64(spec, at[kind]) != part && !cut[kind]++)
                gt4_dbg("part test: car %d part %x:%d is in the set-up as %x:%d", (int)id, kind, (int)part, I32(spec, at[kind] + 4), I32(spec, at[kind]));
            ps = power(fitted);
            if (!(ps >= 0.0f && ps < 2500.0f) || ps > stock * 5.0f + 200.0f)
                if (!wild[kind]++) gt4_dbg("part test: car %d part %x:%d: %d PS, stock %d", (int)id, kind, (int)part, (int)ps, (int)stock);
            if (ps > most[kind]) most[kind] = ps;
            if (!gt4_coop_spec_good(spec, 0) && !refused[kind]++) gt4_dbg("part test: car %d with part %x:%d is refused", (int)id, kind, (int)part);
            if (kind == 2 || kind == 4 || kind == 11 || kind == 14 || kind == 24 || kind == 27) {
                char *s;
                copy(hurt, fitted, sizeof hurt);
                s = hurt + 8 + I32(hurt, 0x490) * 0x178;
                S64(s, at[kind]) = (unsigned)part;
                s = pt_spec(hurt);
                for (j = 0; j < 0x178 && (s[j] == spec[j] || (kind == 11 && j >= 0x11C && j < 0x128)); j++) {} /* (gears it has not got are never set) */
                if (j < 0x178 && unmended[kind]++ % 200 == 0) {
                    const unsigned short *a = (const unsigned short *)(spec + 0x110), *b = (const unsigned short *)(s + 0x110);
                    gt4_dbg("part test: car %d part %x:%d is not mended, at %x: %d %d %d %d %d %d %d %d %d %d %d %d | %d %d %d %d %d %d %d %d %d %d %d %d", (int)id, kind, (int)part, j,
                            a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11]);
                }
            }
        }
    }
    pt_list_free(list);
    /* wheels and wings are bought by name */
    for (k = 29; k <= 30; k++) {
        char *rows = *(char **)(*(char **)(D_006235A8 + 0x134 + k * 4));
        pt_car(record, (unsigned)I32(table, 0x10));
        for (i = 0; i < I32(rows, 8); i++) {
            const s64 id = (s64)k << 32 | (unsigned)I32(rows, 0x10 + i * 8);
            const char *label = pt_label(D_006235A8, id);
            tried[k]++;
            if ((k == 29 ? pt_wheel(label) : pt_wing(label)) != id && !cut[k]++) gt4_dbg("part test: %s is not found by its name", label);
            copy(fitted, record, sizeof record);
            pt_fit(fitted, id, row);
            if (!gt4_coop_spec_good(pt_spec(fitted), 0)) refused[k]++;
        }
    }
    gt4_dbg("part test: %d cars, %d refused as sold", cars, stock_refused);
    for (k = 1; k < 31; k++)
        if (tried[k])
            gt4_dbg("part test: kind %2d: %5d fitted, %5d ids cut, %5d wild powers (most %d PS), %5d refused, %5d not mended", k, tried[k], cut[k], wild[k],
                    (int)most[k], refused[k], unmended[k]);
}

/* GT4_PART_HURT=1: the player's car gets a turbo kit as the old builds left one, and a wing and wheels */
void gt4_part_hurt(char *record) {
    static char row[0x400] __attribute__((aligned(16)));
    s64 list[4];
    char *s = pt_spec(record), *rows;
    int k, n;
    list[0] = -2, list[1] = list[2] = 0;
    if (!pt_list(list, S64(s, 0))) return;
    n = (int)pt_parts(list);
    gt4_dbg("part test: car %d, %d PS", I32(s, 0), (int)power(record));
    for (k = 0; k < n; k++) {
        const s64 part = pt_part(list, k);
        if ((int)(part >> 32) != 14) continue;
        S64(s, 0xB0) = (unsigned)part;
        gt4_dbg("part test: turbo kit %d left without its table", (int)part);
    }
    pt_list_free(list);
    rows = *(char **)(*(char **)(D_006235A8 + 0x134 + 30 * 4));
    pt_fit(record, pt_wing(pt_label(D_006235A8, 30LL << 32 | (unsigned)I32(rows, 0x10 + 5 * 8))), row);
    rows = *(char **)(*(char **)(D_006235A8 + 0x134 + 29 * 4));
    for (k = 0; k < 4; k++) S64(record, 0x470 + k * 8) = (unsigned)I32(rows, 0x10 + 100 * 8);
    gt4_dbg("part test: now %d PS", (int)power(record));
}
