/* A car model's paint: on its body (patches: from a file of their own, or the model's), and on its wheels. GT4 port: one of
   the player's own (paints.h) is the car's paint with the same finish, recoloured */
#include "paints.h"
struct Header { int a; Header *self; };
struct Car { char pad0[0x18]; char *body; Header *paint; char *wheel; Header *wheelPaint; };
struct Model { Car *car; char pad4[0x84]; int wheels; };
extern "C" void func_00458290(Header *, char *, int);
extern "C" void gt4_paint_on(Header *, char *, int);
extern "C" int gt4_paint_test(int paint);

extern "C" void func_00452FA0(Model *m, int paint, Header *patches) {
    Car *car = m->car;
    if (!car) return;
    paint = gt4_paint_test(paint);
    if (!patches) patches = car->paint;
    if (patches && car->body) {
        if (paint >= GT4_PAINT_OWN) gt4_paint_on(patches, car->body, paint);
        else func_00458290(patches, car->body, paint);
    }
    if (m->wheels && car->wheelPaint && car->wheel) func_00458290(car->wheelPaint, car->wheel, paint);
}
