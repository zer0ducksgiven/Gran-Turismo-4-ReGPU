#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers (f12..f14, the flare's r, g, b)
 * through to func_00497838 untouched; natively they are carried explicitly. Without them the sun
 * flare's colour was whatever the native stack held (it drew green). */

struct Obj {
    char pad[8];
    s32 count;
    char padC[0x2C];
    s32 *words;
};

extern "C" s32 func_00497838(Obj *, s32, s32 *, s32, f32, f32, f32);

extern "C" void func_00497F48(Obj *o, s32 value, f32 r, f32 g, f32 b) {
    s32 n = o->count;
    func_00497838(o, value, &o->words[n & ~3], n & 3, r, g, b);
    o->count++;
}
