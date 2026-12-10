#include "types.h"

struct S { char pad[0x60]; s32 unk60; };

/* GT4 port: grid > 6 cars: noted, so the car icon table can be swapped for the 16-slot one (CarIconMaker__render) */
extern "C" void gt4_icon_pairs_note(void *holder) throw();
extern "C" void func_003DF970(S *arg0, s32 arg1) {
    arg0->unk60 = arg1;
    gt4_icon_pairs_note(arg0);
}
