#include "types.h"
#include "vspec.h"
#include "rygar_tyres.h"
struct Obj { s64 f0; s32 f8; s32 fC; };
struct Tmp { s32 f0; s32 f4; s32 f8; s32 fC; s32 f10; char pad[0xC]; };
extern "C" void func_0044A2A8(void *);
extern "C" s32 func_004AE230(Tmp *, char *, s32);
extern "C" s32 func_0057F260(const char *);
extern "C" int func_005A5A30(char *, unsigned, const char *, ...);
struct Ent { s64 id; char name[1]; };
extern Ent D_006235A8;
extern "C" int gt4_car_missing(void *db, long long id);
extern char D_006A7AA0[];

/* GT4 port: the file lists the parts a car can have: their count, then 16 bytes for each, the row's id (its table in the top
 * half) and its stage, in order of the tables. Vspec's own go in between, in a list of our own, and behind those Rygar Edition's
 * snow tyres (front 25, rear 26) for the cars that GT4 sells none. */
extern "C" void *malloc(unsigned);
extern "C" void free(void *);
static int gt4_has_part(const s64 *list, unsigned table, unsigned stage, int any) {
    s64 i;
    for (i = 0; i < list[0]; i++)
        if ((unsigned)(list[1 + i * 2] >> 32) == table && (any || (unsigned)(list[2 + i * 2] & 0xFF) == stage)) return 1;
    return 0;
}
static int gt4_more_part(unsigned car, int i, unsigned *table, unsigned *row, unsigned *stage) {
    int n = 0;
    if (gt4_vspec_part(car, i, table, row, stage)) return 1;
    while (n < i && gt4_vspec_part(car, n, table, row, stage)) n++;
    if (i - n > 1) return 0;
    *table = 25 + (i - n);
    *stage = RYGAR_TYRE_SNOW;
    return (*row = gt4_rygar_snow_tyre(*table, 1)) != 0;
}
static void gt4_add_parts(Obj *self, unsigned car) {
    const int kMore = 34;
    unsigned table, row, stage;
    int k, pass, ours = 0;
    s64 i, j, n;
    if (!self->f8 || !gt4_more_part(car, 0, &table, &row, &stage)) return;
    s64 *old = (s64 *)self->f8;
    s64 *list = (s64 *)malloc((unsigned)(8 + (old[0] + kMore + 1) * 16)); /* + the displacement of the second pass */
    if (!list) return;
    n = old[0];
    for (i = 0; i < 1 + n * 2; i++) list[i] = old[i];
    /* more displacement (17) last, so that it sees the port polish (15) a twin's parts give */
    for (pass = 0; pass < 2; pass++)
    for (k = 0; k < kMore && gt4_more_part(car, k, &table, &row, &stage); k++) {
        if ((table == 17) != pass) continue;
        /* what the disc's car has stays; more displacement (17) is for engines that can be tuned (15, port polish) */
        if (gt4_has_part(list, table, stage, 0) || (table == 17 && !gt4_has_part(list, 15, 0, 1))) continue;
        /* an intercooler (19): for a car that GT4 sells none, with a turbo kit (14, stage 1) or a supercharger (28) to buy */
        if (table == 19 && (stage == 1 ? gt4_has_part(list, 19, 0, 1) : !ours)) continue;
        if (table == 19 && !gt4_has_part(list, 14, 1, 0) && !gt4_has_part(list, 28, 1, 0)) continue;
        if (table == 19) ours = 1;
        i = 0;
        while (i < n && ((unsigned)(list[1 + i * 2] >> 32) < table ||
                         ((unsigned)(list[1 + i * 2] >> 32) == table && (unsigned)(list[2 + i * 2] & 0xFF) < stage))) i++;
        for (j = n * 2; j > i * 2; j--) list[2 + j] = list[j];
        list[1 + i * 2] = ((s64)table << 32) | row;
        list[2 + i * 2] = stage;
        list[0] = ++n;
    }
    free(old);
    self->f8 = (s32)list;
    self->fC = (s32)(8 + n * 16);
}

extern "C" s32 func_00449E10(Obj *self, s64 id) {
    if ((id >> 32) == 0x26) return 0;
    if (id == self->f0) return 1;
    /* GT4 port: a car that is not in the tables has no parts to offer (two such have a list file on the disc) */
    if (gt4_car_missing(&D_006235A8, id)) { func_0044A2A8(self); return 0; }
    Tmp t;
    const char *s = (const char *)&D_006235A8;
    s += 8;
    s32 n = func_0057F260(s);
    char *buf = (char *)__builtin_alloca(n + 0x16 + 0xF & ~0xF);
    func_005A5A30(buf, n + 0x16, D_006A7AA0, s, (s64)gt4_vspec_file_key(0, (unsigned)id)); /* GT4 port: a new car's file is its source's */
    func_0044A2A8(self);
    func_004AE230(&t, buf, 1);
    if (t.f0 == 9) return 0;
    s32 a = t.f10;
    s32 b = t.f8;
    self->f0 = id;
    self->fC = b;
    self->f8 = a;
    gt4_add_parts(self, (unsigned)id);
    return 1;
}
