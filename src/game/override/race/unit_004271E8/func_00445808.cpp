#include "types.h"
#include "paints.h"

struct Obj {
    char pad[0x10];
    s64 unk10;
} __attribute__((aligned(8)));

extern char D_006235A8[];

extern "C" s32 func_00443FB8(void *arg0, s64 arg1);

/* How many paints the car has. GT4 port: with the player's own */
extern "C" s32 func_00445808(Obj *arg0) {
    return func_00443FB8(D_006235A8, arg0->unk10) + gt4_paint_count((u32)arg0->unk10);
}
