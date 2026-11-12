/* GT4 port: the upstream source reads the result's word +0x10 as the next stack array, which
 * only holds with gcc's frame layout; one 20-byte result buffer here. */
#include "types.h"

extern "C" void func_004AE230(void *, s32, s32);
extern "C" void func_00498B28(s32);

extern "C" s32 func_00103B40(s32 arg0) {
    s32 r[8];
    func_004AE230(r, arg0, 1);
    s32 v = r[4];
    func_00498B28(v);
    return v;
}
