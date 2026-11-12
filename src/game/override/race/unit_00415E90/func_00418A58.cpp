#include "types.h"

/* GT4 port: a1 (the output matrix) passes through untouched to func_00421D30 on the EE, which
 * hands it on to func_004875B0(q, out, tx, ty, tz); natively it is passed explicitly. */
extern "C" {
void func_00421D30(s32, s32, f32, f32, f32);

struct func_00418A58_arg0 {
    f32 unk0;
    f32 unk4;
    f32 unk8;
};

void func_00418A58(char *arg0, s32 out) {
    func_00421D30((s32)(arg0 + 0x10), out, ((struct func_00418A58_arg0 *)arg0)->unk0, ((struct func_00418A58_arg0 *)arg0)->unk4, ((struct func_00418A58_arg0 *)arg0)->unk8);
}
}
