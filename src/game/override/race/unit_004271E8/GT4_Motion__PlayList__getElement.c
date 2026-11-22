#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
struct Track_0042A560;
s32 GT4_Motion__PlayList__find_segment_const_2(struct Track_0042A560 *track, f32 t);
struct func_0042A3D8_arg0 {
    char pad0[0x4];
    s32 unk4;
};
s32 GT4_Motion__PlayList__getElement(struct func_0042A3D8_arg0 *arg0, f32 t) {
    return arg0->unk4 + (GT4_Motion__PlayList__find_segment_const_2((struct Track_0042A560 *)arg0, t) << 5);
}
