#include "types.h"
#include "grid_ext.h"

struct Obj00353EB8 {
    char pad0[4];
    s32 unk4;
    char pad8[0x544 - 8];
    u8 unk544;
};

/* The car's 16-byte record at conductor+0xCA58. GT4 port: grid > 6 cars: the conductor holds six (they end at the
   push records, +0xCAB8): cars 6.. use overflow storage (they wrote over the push records and, past 26 cars, the
   course pointer at +0xCBD8) */
extern "C" s32 func_00353EB8(struct Obj00353EB8 *arg0) {
    return (s32)gt4_grid_slot((void *)arg0->unk4, 0xCA58, 0x10, arg0->unk544);
}
