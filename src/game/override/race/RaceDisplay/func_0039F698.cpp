#include "types.h"

struct Obj {
    char pad0[0x6C];
    f32 angle;
};

extern "C" void RaceEntryCar__update(int on);
extern "C" void func_004A53F8(...);
extern "C" void func_004A7844(f32 x, f32 y, f32 z);
extern "C" void gt4_coop_names_draw(char *display); /* GT4 port: co-op, src/game/runtime/coop_names.c */

extern "C" void func_0039F698(Obj *o) {
    gt4_coop_names_draw((char *)o); /* port: before the HUD's own shift, which follows */
    RaceEntryCar__update(1);
    func_004A53F8(o);
    func_004A7844(0.0f, -o->angle, 0.0f);
    RaceEntryCar__update(0);
}
