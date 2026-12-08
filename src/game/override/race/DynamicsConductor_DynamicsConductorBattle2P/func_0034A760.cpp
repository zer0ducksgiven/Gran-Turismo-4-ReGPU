#include "types.h"
#include "grid_ext.h"

struct Obj {
    char pad0[4];
    char *unk4;
    char pad1[0x544 - 8];
    u8 unk544;
};

/* Field +0x18 of the car's push record (0x30 each at +0xCAB8). GT4 port: grid > 6 cars: past six, overflow */
extern "C" f32 func_0034A760(struct Obj *arg0) {
    char *p = (char *)gt4_grid_slot(arg0->unk4, 0xCAB8, 0x30, arg0->unk544);
    return *(f32 *)(p + 0x18);
}
