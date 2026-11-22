#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
struct Obj003C66F0 {
    char pad0[0x14];
    s32 unk14;
    char pad1[0x24 - 0x14 - 4];
    char *unk24;
};
extern "C" void func_003C6860(char *src, f32 a, f32 b, f32 c, f32 d);
extern "C" void func_003C66F0(Obj003C66F0 *arg0, s32 arg1, f32 a, f32 b, f32 c, f32 d) {
    func_003C6860(arg0->unk24 + arg1 * 0x10, a, b, c, d);
}
