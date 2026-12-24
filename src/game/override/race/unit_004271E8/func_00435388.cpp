/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "vspec.h"
struct Word { int value; Word(int v) : value(v) {} Word(const Word &w) : value(w.value) {} };
struct Blob { Word first; int pad; long long d[0x97]; };
struct Ent { long long a; long long flags; long long c; long long d; };
struct O { char pad[0x7D08]; Blob b; int idx; };
extern "C" void func_00435690(O *, int);
extern "C" void gt4_car_aids(void *record, void *car, int made); /* GT4 port */
extern "C" void func_00435388(O *self, int idx, const Blob *src) {
    gt4_oil_keep((char *)self); /* GT4 port: the car left behind */
    Word saved(self->b.first.value);
    self->b = *src;
    self->idx = idx;
    self->b.first = saved;
    Ent *e = (Ent *)((char *)self + (idx << 5) + 8);
    e->flags |= 2;
    gt4_car_aids(e, &self->b, 0); /* GT4 port: the driving aids option, in a car not given it yet */
    func_00435690(self, idx);
}
static_assert(sizeof(Blob) == 0x4C0 && sizeof(Ent) == 0x20, "sizes");
