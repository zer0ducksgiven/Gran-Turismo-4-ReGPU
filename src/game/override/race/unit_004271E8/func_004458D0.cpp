/* A paint of the car: its VARIATION row. GT4 port: the player's own (paints.h) come after the disc's, each the row of the
   paint whose finish it has, with its own colour */
#include "paints.h"
struct Obj { char pad[0x10]; unsigned long long f10; };
struct Out { int f0; int f4; int f8; int fC; char pad10[0x14]; unsigned chip[4]; };
struct Tab;
extern Tab *D_00623784;
extern char D_006235A8[];
extern "C" int func_00443FB8(void *, long long);
extern "C" int func_00449210(Tab *, unsigned int);
extern "C" void SPEC_DATABASE__DatabaseTable__getRowN(Tab *, int, Out *);
static int disc(unsigned long long car, int idx, Out *out) {
    int n = func_00443FB8(D_006235A8, (long long)car);
    if (idx >= n) return 0;
    int base = func_00449210(D_00623784, (unsigned)car);
    if (base == -1) return 0;
    for (int i = 0; i < n; i++) {
        SPEC_DATABASE__DatabaseTable__getRowN(D_00623784, base + i, out);
        if (out->f4 == idx + 1) return 1;
    }
    return 0;
}
extern "C" int gt4_paint_chips(unsigned long long car, unsigned *chips, int most) {
    Out row[2]; /* a row is shorter than its 0x40 bytes of room */
    int n = func_00443FB8(D_006235A8, (long long)car), i, c;
    if (n > most) n = most;
    for (i = 0; i < n; i++) {
        int there = disc(car, i, row);
        for (c = 0; c < 4; c++) chips[i * 4 + c] = there ? row[0].chip[c] : 0;
    }
    return n < 0 ? 0 : n;
}
extern "C" int gt4_car_missing(void *db, long long id);
extern "C" long long gt4_stand_car(void *db);
extern "C" long long func_004457B0(void *car);

extern "C" int func_004458D0(Obj *o, int idx, Out *out) {
    /* GT4 port: a car that is not in the tables has no paints either: the stand-in's (getRow_2) */
    if (gt4_car_missing(D_006235A8, *(long long *)o)) {
        long long car = gt4_stand_car(D_006235A8), paint = func_004457B0(&car);
        return paint != -1 && disc((unsigned long long)paint, 0, out);
    }
    int n = func_00443FB8(D_006235A8, (long long)o->f10);
    int paint = idx < n ? -1 : gt4_paint_find((unsigned)o->f10, idx - n);
    if (paint < 0) return disc(o->f10, idx < n ? idx : 0, out); /* none of that number (any more): the car's first */
    unsigned chips[64 * 4];
    int paints = gt4_paint_chips(o->f10, chips, 64);
    if (!disc(o->f10, gt4_paint_finish(paint, chips, paints), out)) return 0;
    out->f4 = idx + 1;
    out->chip[0] = (out->chip[0] & 0xFF000000) | gt4_paint_rgb(paint);
    return 1;
}
/* A model's number of the car's paint: GT4's, or for one of the player's the finish paint's above GT4_PAINT_OWN + its own */
extern "C" int gt4_paint_number(unsigned long long car, int order) {
    int n = func_00443FB8(D_006235A8, (long long)car);
    int paint = order < n ? -1 : gt4_paint_find((unsigned)car, order - n);
    if (paint < 0) return order < n ? order : 0;
    unsigned chips[64 * 4];
    int paints = gt4_paint_chips(car, chips, 64);
    return gt4_paint_finish(paint, chips, paints) << 16 | (GT4_PAINT_OWN + paint);
}
extern "C" void gt4_paint_on(void **patches, void *body, int number) {
    int paint = (number & 0xFFFF) - GT4_PAINT_OWN;
    unsigned chips[64 * 4];
    if (patches[1] != patches) return; /* not relocated (func_00458290) */
    int paints = gt4_paint_chips(42ULL << 32 | gt4_paint_variation(paint), chips, 64); /* 42: the VARIATION table */
    gt4_paint_put(paint, patches, body, chips, paints);
}
extern "C" int gt4_paint_disc(Obj *car) { return func_00443FB8(D_006235A8, (long long)car->f10); }
