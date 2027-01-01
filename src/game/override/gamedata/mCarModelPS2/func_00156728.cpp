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

/* the models whose paint was chosen since they were last drawn (func_00156700) */
extern "C" void gt4_dmac_wait_refs(unsigned lo, unsigned hi);
static Obj *g_later[16];
extern "C" void gt4_paint_later(void *model) {
    int i, room = 0;
    for (i = 0; i < 16; i++) {
        if (g_later[i] == (Obj *)model) return;
        if (g_later[i] == 0) room = i;
    }
    g_later[room] = (Obj *)model;
}
/* before the car is drawn: its paint, once the list before is through */
extern "C" void gt4_paint_due(void *model) {
    for (int i = 0; i < 16; i++)
        if (g_later[i] == (Obj *)model) {
            int paint = *(int *)((char *)model + 0x54);
            g_later[i] = 0;
            gt4_dmac_wait_refs(0, 0x7FFFFFFFu);
            func_00156728((Obj *)model, paint < 0 ? 0 : paint);
        }
}
