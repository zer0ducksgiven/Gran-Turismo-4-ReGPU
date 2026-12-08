#include "types.h"
#include "grid_ext.h"

struct func_0034A8B0_arg0 {
    char pad0[0x4];
    char *unk4;
    char pad8[0x544 - 0x8];
    u8 unk544;
};

extern "C" s32 func_0034A8B0(struct func_0034A8B0_arg0 *arg0, f32 *arg1, f32 *arg2) {
    f32 *o1 = arg1;
    u32 idx = arg0->unk544;
    char *base = arg0->unk4;
    /* GT4 port: grid > 6 cars: push record idx (0x30 each at +0xCAB8) past the game's six is overflow storage */
    char *p = (char *)gt4_grid_slot(base, 0xCAB8, 0x30, (int)idx);
    if (*(s32 *)(p + 0x24) == 0) {
        f32 z = 0.0f;
        *arg2 = z;
        *o1 = z;
        return 0;
    }
    *o1 = *(f32 *)(p + 0x20);
    *arg2 = *(f32 *)(p + 0x1C);
    return 1;
}
