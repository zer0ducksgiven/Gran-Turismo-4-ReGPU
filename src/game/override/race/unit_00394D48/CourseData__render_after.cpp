/* GT4 port: MIPS render_after tail-calls render_model with f12-f14 still live; the caller
   (RacePS2Base__render_after) passes (course, f32, f32, f32). */
#include "types.h"

struct Obj {
    char pad[0x44];
    s32 unk44;
    s32 unk48;
};

extern "C" void CourseData__render_model(void *self, void *obj, void *p, f32 x, f32 y, f32 z);

extern "C" void CourseData__render_after(Obj *arg0, f32 x, f32 y, f32 z) {
    CourseData__render_model(arg0, (void *)arg0->unk44, (void *)arg0->unk48, x, y, z);
}
