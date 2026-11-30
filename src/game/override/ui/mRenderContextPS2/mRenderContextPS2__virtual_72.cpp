#include "types.h"

/* port: mRenderContextPS2 slot 0x248 draws a quad: the MIPS jumps straight to func_004A6788 with
   the eight floats the caller left in f12-f19 (x0, y0, x1, y1, u0, v0, u1, v1). The decomp's
   (void) made it a recompiled int wrapper, so self went in as the first float and the last was lost. */
extern "C" void func_004A6788(f32, f32, f32, f32, f32, f32, f32, f32);

extern "C" void mRenderContextPS2__virtual_72(void *self, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1) {
    (void)self;
    func_004A6788(x0, y0, x1, y1, u0, v0, u1, v1);
}
