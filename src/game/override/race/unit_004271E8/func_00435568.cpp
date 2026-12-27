#include "types.h"
struct F0 { unsigned a : 1; };
struct F1 { long long pad : 1; long long x : 32; };
struct F2 { long long pad : 2; long long y : 32; };
struct Ent { s64 f0; s64 w; int f10; int f14; int pad[2]; };
#include "vspec.h"
extern "C" void gt4_car_aids(void *record, void *car, int made); /* GT4 port */
extern "C" void func_003434A8(void *, int);
extern "C" void func_00440EC8(void *, long long);
extern "C" void func_00440F78(void *);
extern "C" int func_00441298(void *, int);

extern char D_006235A8[];
extern "C" int gt4_car_missing(void *db, long long id);

extern "C" int func_00435568(char *o, int idx, char *b) {
    Ent *e = (Ent *)(o + (idx << 5) + 8);
    if (*(int *)&e->w & 1) {
        int fx = ((F1 *)&e->w)->x;
        if ((fx & 1) == 0) {
            func_00440EC8(b, e->f0);
            gt4_vspec_new_car(b, e->f0); /* GT4 port */
            func_00441298(b, ((F2 *)&e->w)->y & 0x7F);
            /* GT4 port: a car that is not in the tables has the stand-in's paints: its own paint's number is kept for later */
            if (gt4_car_missing(D_006235A8, e->f0)) {
                for (int i = 0; i < 3; i++) *(u8 *)(b + 8 + i * 0x178 + 0x18) = (u8)(((F2 *)&e->w)->y & 0x7F);
            }
            func_003434A8(b + 0x4A0, e->f14);
            func_00440F78(b);
            gt4_used_fit(o, idx, e->f0, b); /* GT4 port: a used car's parts from Z-tune's random lots */
            gt4_car_aids(e, b, 1); /* GT4 port: the driving aids option */
            *(int *)(o - 0x7E0C + 0x10000) = 1;
            return 1;
        }
    }
    *(int *)(o - 0x7E0C + 0x10000) = 0;
    return 0;
}
