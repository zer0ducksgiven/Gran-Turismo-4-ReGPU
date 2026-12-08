/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
typedef int s32;
struct Pair { s32 a, b; };
struct Cnt { s32 count; };
struct Inner { char pad[0x60]; Cnt *f60; };
struct Obj {
    char pad0[0x6C]; s32 f6C; Pair *f70; Inner *f74; char pad78[4]; s32 f7C;
};
struct Local { char b[0x40]; };
extern "C" s32 func_001052E0(void *, s32, s32, s32);
extern "C" void func_001059F8(void *, s32, s32);
extern "C" void func_00105280(void *, s32);
extern "C" void func_00393D20(Obj *, s32, void *, s32, s32, s32);
extern "C" void CarIconMaker__render(Obj *self) {
    if (self->f7C == 0) {
        s32 i = 0;
        s32 lim = self->f6C;
        if (gt4_grid_on() && lim > GT4_GRID_GAME) lim = GT4_GRID_GAME; /* GT4 port: grid > 6 cars: only the 6 icon slots exist */
        while (i < self->f74->f60->count && i < lim) {
            struct { Local v; char pad[96]; } loc__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
            Local &loc = loc__gt4buf.v;
            s32 off = i * 8;
            func_001052E0(&loc, 2, 0x60, 0x40);
            func_00393D20(self, i, &loc, 0x80, 0x40, 0);
            func_001059F8(&loc, ((Pair *)((char *)self->f70 + off))->a, 2);
            func_00105280(&loc, 2);
            func_001052E0(&loc, 2, 0x40, 0x20);
            func_00393D20(self, i, &loc, 0x40, 0x20, 1);
            func_001059F8(&loc, ((Pair *)((char *)self->f70 + off))->b, 2);
            func_00105280(&loc, 2);
            i++;
        }
        self->f7C = self->f7C + 1;
    }
}
