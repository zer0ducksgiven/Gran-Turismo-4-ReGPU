/* GT4 port: MIPS 0x397188 passes its caller's f12/f13/f14 straight to VisionList::getVoronoi
   (0x4580F0) when a2 is non-null. The imported source took (self, obj, p) and called getVoronoi
   with p only, so x/y/z were stack garbage on x86. */
#include "types.h"

struct Ref {
    s32 id;
};

extern "C" Ref *VisionList__getVoronoi(void *p, f32 x, f32 y, f32 z);
extern "C" void func_003971F0(void *self, void *obj, s32 id);

extern "C" void CourseData__render_model(void *self, void *obj, void *p, f32 x, f32 y, f32 z) {
    if (obj == 0)
        return;
    if (p != 0)
        func_003971F0(self, obj, VisionList__getVoronoi(p, x, y, z)->id);
    else
        func_003971F0(self, obj, 0);
}
