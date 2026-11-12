/* GT4 port: MIPS 0x397130 leaves f12-f14 live for CourseData__render_model. The only caller
   (RacePS2Base__render_reflection) passes (self, f32, f32, f32, s32 flag); the imported source
   took (self, flag) and so read the first float as the flag. */
#include "types.h"

struct Obj00397130 {
    u8 pad0[0x34];
    s32 unk34;
    s32 unk38;
};

extern "C" void CourseData__render_model(void *self, void *obj, void *p, f32 x, f32 y, f32 z);

extern "C" void func_00397130(struct Obj00397130 *arg0, f32 x, f32 y, f32 z, s32 arg1) {
    s32 v1 = arg0->unk34;
    s32 var_a2 = 0;

    if (arg1 != 0) {
        var_a2 = arg0->unk38;
    }
    CourseData__render_model(arg0, (void *)v1, (void *)var_a2, x, y, z);
}
