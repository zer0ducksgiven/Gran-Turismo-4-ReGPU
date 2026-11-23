#include "types.h"

struct Obj {
    char pad[0xE0];
    f32 unkE0;
};

extern "C" float func_00370010(Obj *arg0, f32 arg1);

extern "C" float func_003701A0(Obj *arg0) {
    return func_00370010(arg0, arg0->unkE0); /* MIPS: a0 passed through, f12 = unkE0 */
}
