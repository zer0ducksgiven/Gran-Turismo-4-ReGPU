#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
struct Inner {
    char pad[0xB0];
    s32 unkB0;
};
struct Obj {
    char pad[0x4];
    Inner *unk4;
};
extern "C" s32 func_003DDFF0(s32 self, void *found, s32 maxCount, s32 steps, f32 baseTime);
extern "C" s32 func_00396078(Obj *arg0, void *found, s32 maxCount, s32 steps, f32 baseTime) {
    return func_003DDFF0(arg0->unk4->unkB0, found, maxCount, steps, baseTime);
}
