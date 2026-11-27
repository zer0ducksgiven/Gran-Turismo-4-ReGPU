#include "types.h"
/* port: the car's step, spd/60 s at the PS2's 60 Hz; with GT4_PHYS_DIV=n the race steps n physics
   ticks a frame (func_0034DB30), so the step is spd/(60n) s and its rate 60n/spd. n = 1 keeps the
   PS2's own constants. */
extern "C" int gt4port_phys_div; /* func_0034DB30 */

struct Sub_003658A0 {
    char pad[0x444];
    f32 unk444;
    f32 unk448;
    f32 unk44C;
};

struct Obj_003658A0 {
    char pad[0x104];
    struct Sub_003658A0 sub;
};

extern "C" void func_003658A0(struct Obj_003658A0 *arg0) {
    struct Sub_003658A0 *s = &arg0->sub;
    f32 t = s->unk444;
    const int n = gt4port_phys_div;

    if (n <= 1) {
        s->unk448 = t * 0.016666666f;
        s->unk44C = 60.0f / t;
    } else {
        s->unk448 = t * (1.0f / (60.0f * (f32)n));
        s->unk44C = (60.0f * (f32)n) / t;
    }
}
