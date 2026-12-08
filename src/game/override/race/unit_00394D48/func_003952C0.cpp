#include "grid_ext.h"
typedef int I128 __attribute__((mode(TI)));
struct Section { char p0[0x10]; I128 *e10; char p14[4]; I128 *entries; char p1c[4];
  I128 &get(int i) { return entries[i]; } };
struct Runway { char p0[0x5C]; I128 *entries; char p60[0x3C]; Section *sections;
  I128 &get(int i) { return entries[i]; }
  Section &section(int i) { return sections[i]; } };
struct Obj { int p0; int course; char p8[0xA8]; int section; };
extern "C" Runway *CourseData__getRunway(int);
static I128 slot_raw(Obj *self, int idx) {
    if (self->section < 0) {
        return CourseData__getRunway(self->course)->get(idx);
    }
    return CourseData__getRunway(self->course)->section(self->section).get(idx);
}
extern "C" I128 func_003952C0(Obj *self, int idx) {
    /* GT4 port: grid > 6 cars: slots past the game's six continue the lane (idx & 1) one row
       further back each, stepping by the distance between the lane's first two rows (slots l, l+2) */
    if (idx >= GT4_GRID_GAME && gt4_grid_on()) {
        int l = idx & 1, r = idx >> 1, k;
        I128 a = slot_raw(self, l), b = slot_raw(self, l + 2);
        float fa[4], fb[4];
        __builtin_memcpy(fa, &a, 16);
        __builtin_memcpy(fb, &b, 16);
        for (k = 0; k < 3; k++)
            fa[k] += (float)r * (fb[k] - fa[k]);
        __builtin_memcpy(&a, fa, 16);
        return a;
    }
    return slot_raw(self, idx);
}
