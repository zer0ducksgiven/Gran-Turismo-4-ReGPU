#include "types.h"

struct Obj {
    char pad0[0xF0];
    s64 unkF0;
};
/* GT4 port: the wheel id is 64-bit; passing it as int dropped the table in its high word */
extern "C" void func_00446E60(s64 arg0, void *arg1);
struct Blob { char data[8]; };
extern "C" void func_00446ED8(Obj *arg0, void *gt4_p1) {
    /* a wheel with no row (a Spec II save's, without its data) is no wheel: func_00446E60 leaves the name as it was, and
       the car then never finishes loading */
    *(Blob *)gt4_p1 = Blob{ "default" }; /* the no-wheel name (D_006A2578, func_003B5AF8) */
    func_00446E60(arg0->unkF0, gt4_p1);
}
