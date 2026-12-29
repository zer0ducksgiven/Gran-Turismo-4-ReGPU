/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;

extern char D_006235A8[];
extern "C" int SPEC_DATABASE__DatabaseStorage__getRow(void *storage, long long id, void *row);
extern "C" void func_00441950(void *, void *, void *);
extern "C" void func_00441970(void *, void *, void *);
extern "C" void func_004419E0(void *, void *, void *);
extern "C" void func_00441B20(void *, void *, void *);
extern "C" void func_00441C58(void *, void *, void *);
extern "C" void func_00441E28(void *, void *, void *);
extern "C" void func_00441E78(void *, void *, void *);
extern "C" void func_00441EE0(void *, void *, void *);
extern "C" void func_004421D0(void *, void *, void *);
extern "C" void func_00442218(void *, void *, void *);
extern "C" void func_00442358(void *, void *, void *);
extern "C" void func_004427B8(void *, void *, void *);
extern "C" void func_00442800(void *, void *, void *);
extern "C" void func_004428B8(void *, void *, void *);
extern "C" void func_00442900(void *, void *, void *);
extern "C" void func_00442A58(void *, void *, void *);
extern "C" void func_00442AA0(void *, void *, void *);
extern "C" void func_00442AE8(void *, void *, void *);
extern "C" void func_00442C40(void *, void *, void *);
extern "C" void func_00442CE0(void *, void *, void *);
extern "C" void func_00442D60(void *, void *, void *);
extern "C" void func_00442DE8(void *, void *, void *);
extern "C" void func_00442E80(void *, void *, void *);
extern "C" void func_00442EC8(void *, void *, void *);
extern "C" void func_00442F10(void *, void *, void *);
extern "C" void func_00443040(void *, void *, void *);
extern "C" void func_004430B8(void *, void *);
extern "C" void func_004430D0(void *, void *, void *);
extern "C" void func_004430D8(void *, void *, void *);
extern "C" void func_004430F0(void *, void *, void *);
extern "C" void func_004431F8(void *, void *, void *);
extern "C" void func_004458D0(void *, signed char, void *);
extern "C" u8 func_004461F8(void *);

struct Src {
    long long f0;
    char pad8[0x10];
    signed char f18;
    char pad19[7];
    long long f20, f28, f30, f38, f40, f48, f50, f58, f60, f68, f70, f78, f80, f88, f90, f98;
    long long fA0, fA8, fB0, fB8, fC0, fC8, fD0, fD8, fE0, fE8, fF0, fF8, f100, f108;
    char pad110[0x4E];
    u16 f15E;
    char pad160[2];
    u8 f162;
    u8 f163;
};

struct Dst {
    char pad0;
    u8 f1;
    char pad2[2];
    u8 f4;
    char pad5[2];
    u8 f7;
    u8 f8;
    char pad9[0x1B];
    u8 f24;
    u8 f25;
    u8 f26;
    char pad27[0x98];
    u8 nBF;
    signed char bC0[0x18];
    s16 hD8[0x18];
    s16 f108;
    s16 f10A;
    u8 f10C;
    char pad10D[6];
    u8 f113;
    char pad114[0xC];
    u8 f120;
    char pad121[0x17];
    s16 h138[0xE];
    char pad154;
    u8 n155;
};

struct Rows {
    char r0[0x10];
    char r10[0x10];
    char r20[0x30];
    char r50[0x80];
};

/* GT4 port: an intercooler cools what a turbo or supercharger blows in. GT4 sells them for cars that have a turbo, and its
 * parts raise the torque whatever else is fitted; Vspec sells them for every car with a kit to buy, so there it takes
 * boost (the turbine's, set in f113 above) or a supercharger for one to do anything. */
extern "C" int gt4_vspec_feature(const char *key);

/* GT4 port: each engine part multiplies the torque at low revs (f10C, in hundredths), which is one byte. A supercharger's is
 * 2.25, so with the exhaust, chip, polish and balancing the product passed 255 and began again at 0: one more part and the
 * car lost power. It stops at 255 here. The part works on 100, which leaves its own share to multiply by. */
static void fit(void (*part)(void *, void *, void *), Src *a, Dst *d, void *row) {
    const int low = d->f10C;
    d->f10C = 100;
    part(a, d, row);
    const int now = low * d->f10C / 100;
    d->f10C = (u8)(now > 255 ? 255 : now);
}

/* GT4 port: a part with no row (a Spec II part in a save, without its disc or specii_cars.bin) left the caller's buffer
 * with the row read before it, which the part's loader then took for its own. The car's stock part of that place stands in
 * (DEFAULT_PARTS, by the places func_00444480 fills a new car with), and where there is none the part is left out. An id of
 * -1 is the game's own "no part": the loaders that run for it run as they did. */
extern "C" int SPEC_DATABASE__DatabaseStorage__IsExistID(int storage, long long id);
extern "C" void gt4_dbg(const char *, ...);

static int has_row(long long id) { return SPEC_DATABASE__DatabaseStorage__IsExistID((int)D_006235A8, id); }

/* DEFAULT_PARTS' column of the part at place 4 to 29 */
static const signed char stock_of[26] = { 0, 1, 5, 11, 9, 10, 2, 23, 24, 25, 8, 7, 6, 14, 15, 16, 17, 12, 13, 21, 20, 22, 19, 18, 3, 4 };

/* The row of the part at place (the car's ids from +0, eight bytes each) into row; 0: none, its loader is not to run */
static int part_row(Src *a, int place, void *row) {
    long long id = ((long long *)a)[place];
    if (id != -1 && !has_row(id)) {
        long long car[4], parts[26];
        const long long lost = id;
        id = -1;
        if (place >= 4 && place < 30 && has_row(a->f0)) {
            SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, a->f0, car); /* (GENERIC_CAR: its DEFAULT_PARTS id first) */
            if (car[0] != -1 && has_row(car[0])) {
                SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, car[0], parts);
                id = parts[stock_of[place - 4]];
                if (id != -1 && !has_row(id)) id = -1;
            }
        }
        gt4_dbg("car %08X: part %d:%08X has no row, %s", (unsigned)a->f0, (int)(lost >> 32), (unsigned)lost, id == -1 ? "left out" : "the stock one instead");
        if (id == -1) return 0;
    }
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, id, row);
    return 1;
}

/* GT4 port: a car with no row at all (an imported Spec II car, without its disc or specii_cars.bin) has no parts to read
 * either, and the physics of an empty sheet closes the game (the Home page works out your car's power). It is given a
 * small stock car's parts here, in a copy: the save keeps its own ids, and it is itself again with the image. */
extern "C" long long func_00443E00(void *db, int name, int table);

static Src *stand_in(const Src *a, long long *sheet) {
    static const char label[] = "crx_15i_83";
    long long car[4], parts[26];
    int i;
    for (i = 0; i < 47; i++) sheet[i] = ((const long long *)a)[i]; /* (CarEquipments: 0x178 bytes) */
    sheet[0] = func_00443E00(D_006235A8, (int)label, 0);
    if (sheet[0] == -1) return 0;
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, sheet[0], car);
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, car[0], parts);
    for (i = 4; i < 30; i++) sheet[i] = parts[stock_of[i - 4]];
    for (i = 30; i < 34; i++) sheet[i] = -1;
    gt4_dbg("car %08X: no such car here, read as a stock %s", (unsigned)((const long long *)a)[0], label);
    return (Src *)sheet;
}

/* GT4 port: the sheet func_00444480 builds for a car with no rows has the stand-in's parts under the car's own id, and the
 * save keeps it once you get in. With the car's rows back, its sheets are built again as its own. Such a sheet is known by
 * the stand-in's chassis (no shop sells one) on a car whose own is another. car: the three sheets from +8. */
extern "C" int func_00444480(void *sheet, long long id);
extern "C" void gt4_vspec_new_car(void *car, long long id);
extern "C" int func_00448820(long long id, void *info);
extern "C" int func_00448948(void *info);
extern "C" void func_00343420(void *wear, int locked);

extern "C" void gt4_mend_stood_in(char *car, const long long *sheet) {
    static const char label[] = "crx_15i_83";
    static long long chassis;
    static int place; /* 0: not yet looked up */
    long long ref[4], parts[26], built[47];
    int i, s;
    if (!place) {
        const long long crx = func_00443E00(D_006235A8, (int)label, 0);
        if (crx == -1) return;
        SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, crx, ref);
        SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, ref[0], parts);
        for (i = 4; i < 30; i++)
            if ((parts[stock_of[i - 4]] >> 32) == 6) { place = i; chassis = parts[stock_of[i - 4]]; break; }
        if (!place) return;
    }
    if (sheet[place] != chassis || sheet[0] == func_00443E00(D_006235A8, (int)label, 0) || !has_row(sheet[0])) return;
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, sheet[0], ref);
    if (ref[0] == -1 || !has_row(ref[0])) return;
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, ref[0], parts);
    if (parts[stock_of[place - 4]] == chassis) return;
    const long long id = sheet[0];
    long long info[4];
    if (!func_00448820(id, info)) return;
    const u8 locked = func_00448948(info) != 0; /* (the car's own flag, as func_00440EC8 gives each sheet) */
    for (s = 0; s < 3; s++) {
        long long *old = (long long *)(car + 8 + s * 0x178);
        if (old[0] != id || old[place] != chassis) continue;
        for (i = 0; i < 47; i++) built[i] = 0; /* (as the game clears a car before it builds it: func_0043E240) */
        if (!func_00444480(built, id)) continue;
        if (old[30] != -1) built[30] = old[30]; /* (wheels) */
        ((u8 *)built)[0x18] = ((u8 *)old)[0x18]; /* paint */
        ((u8 *)built)[0x166] = locked;
        for (i = 0; i < 47; i++) old[i] = built[i];
    }
    func_00343420(car + 0x4A0, locked); /* (and its wear is its own car's: a car that does not wear starts clean) */
    gt4_vspec_new_car(car, id);
    gt4_dbg("car %08X: it has its rows now, built again as its own", (unsigned)id);
}

/* GT4 port: a test aid. GT4_TEST_CAR=its row's number, with GT4_TEST_MUFFLER, _TURBO and _NATUNE=the rows' numbers
 * (tools/specdb.py), fits a car with those parts, as the shop would. */
extern "C" int gt4_envint(const char *name);
static void test_parts(long long *q) {
    int row;
    if ((row = gt4_envint("GT4_TEST_MUFFLER")) > 0) q[26] = 20LL << 32 | row;
    if ((row = gt4_envint("GT4_TEST_TURBO")) > 0) q[22] = 14LL << 32 | row;
    if ((row = gt4_envint("GT4_TEST_NATUNE")) > 0) q[21] = 13LL << 32 | row;
}

extern "C" void func_004413C8(Src *a, Dst *d) {
    Rows rows;
    long long sheet[47];
    int i;
    if (a->f0 != -1 && !has_row(a->f0)) {
        Src *other = stand_in(a, sheet);
        if (other) a = other;
    }
    if (gt4_envint("GT4_TEST_CAR") == (int)a->f0) test_parts((long long *)a);
    d->f10A = 1000;
    d->f10C = 100;
    d->f113 = 0;
    if (part_row(a, 4, rows.r0)) func_00441950(a, d, rows.r0);
    if (part_row(a, 5, rows.r10)) func_00441970(a, d, rows.r10);
    if (part_row(a, 14, rows.r20)) func_004419E0(a, d, rows.r20);
    if (part_row(a, 6, rows.r0)) func_00441B20(a, d, rows.r0);
    if (part_row(a, 7, rows.r50)) func_00441C58(a, d, rows.r50);
    if (part_row(a, 8, rows.r0)) func_00441E28(a, d, rows.r0);
    if (part_row(a, 9, rows.r0)) func_00441E78(a, d, rows.r0);
    if (part_row(a, 10, rows.r0)) func_00441EE0(a, d, rows.r0);
    if (part_row(a, 11, rows.r0)) func_004421D0(a, d, rows.r0);
    if (part_row(a, 12, rows.r0)) func_00442218(a, d, rows.r0);
    if (part_row(a, 13, rows.r0)) func_00442358(a, d, rows.r0);
    if (a->f78 != -1) {
        if (part_row(a, 15, rows.r0)) func_004427B8(a, d, rows.r0);
    }
    if (part_row(a, 16, rows.r0)) func_00442800(a, d, rows.r0);
    if (a->f88 != -1) {
        if (part_row(a, 17, rows.r0)) fit(func_004428B8, a, d, rows.r0);
    }
    if (a->f90 != -1) {
        if (part_row(a, 18, rows.r0)) fit(func_00442900, a, d, rows.r0);
    }
    if (a->f98 != -1) {
        if (part_row(a, 19, rows.r0)) fit(func_00442A58, a, d, rows.r0);
    }
    if (a->fA0 != -1) {
        if (part_row(a, 20, rows.r0)) fit(func_00442AA0, a, d, rows.r0);
    }
    if (a->fA8 != -1) {
        if (part_row(a, 21, rows.r0)) fit(func_00442AE8, a, d, rows.r0);
    }
    if (part_row(a, 22, rows.r0)) fit(func_00442C40, a, d, rows.r0);
    if (a->fB8 != -1) {
        if (part_row(a, 23, rows.r0)) func_00442CE0(a, d, rows.r0);
    }
    if (a->fC0 != -1) {
        if (part_row(a, 24, rows.r0)) func_00442D60(a, d, rows.r0);
    }
    if (a->fC8 != -1) {
        if (part_row(a, 25, rows.r0)) func_00442DE8(a, d, rows.r0);
    }
    if (a->fD0 != -1) {
        if (part_row(a, 26, rows.r0)) fit(func_00442E80, a, d, rows.r0);
    }
    if (a->fD8 != -1 && (d->f113 || a->f108 != -1 || !gt4_vspec_feature("missing_parts"))) {
        if (part_row(a, 27, rows.r0)) fit(func_00442EC8, a, d, rows.r0);
    }
    if (a->f108 != -1) {
        if (part_row(a, 33, rows.r0)) fit(func_004431F8, a, d, rows.r0);
    }
    if (part_row(a, 28, rows.r0)) func_00442F10(a, d, rows.r0);
    if (part_row(a, 29, rows.r0)) func_00443040(a, d, rows.r0);
    func_004430B8(a, d);
    if (a->f100 != -1) {
        if (part_row(a, 32, rows.r0)) func_004430D0(a, d, rows.r0);
    }
    if (a->fF8 != -1) {
        if (part_row(a, 31, rows.r0)) func_004430D8(a, d, rows.r0);
    }
    if (a->f18 == -1) a->f18 = 0;
    func_004458D0(a, a->f18, rows.r0);
    func_004430F0(a, d, rows.r0);
    {
        u8 v = d->f24;
        d->f25 = v;
        d->f26 = v >> 1;
    }
    d->f120 = func_004461F8(a);
    SPEC_DATABASE__DatabaseStorage__getRow(D_006235A8, a->f0, rows.r0);
    d->f1 = ((u8 *)&rows)[0x13];
    d->f4 = ((u8 *)&rows)[0x14];
    for (i = d->n155 + 1; i < 12; i++) d->h138[i] = -1;
    for (i = d->nBF; i < 16; i++) {
        d->bC0[i] = -1;
        d->hD8[i] = 0;
    }
    d->f7 = a->f163;
    d->f8 = a->f162;
    if (a->f15E != 0) d->f108 = a->f15E;
}
