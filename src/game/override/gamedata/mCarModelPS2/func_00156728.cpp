/* A menu's car model gets a paint of its car's. GT4 port: the player's own follow the disc's */
#include "paints.h"
struct Obj { char pad[0x89C]; void *patches; };
extern "C" void func_00452FA0(void *, int, void *);
extern "C" int gt4_paint_number(unsigned long long variation, int order);

extern "C" void func_00156728(Obj *self, int paint) {
    unsigned car = gt4_paint_model_variation(self);
    if (car) paint = gt4_paint_number(42ULL << 32 | car, paint); /* 42: the VARIATION table */
    func_00452FA0((char *)self + 0x2A4, paint, self->patches);
}
