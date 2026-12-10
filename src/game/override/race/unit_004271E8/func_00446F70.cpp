#include "types.h"

struct Obj {
    char pad0[0x100];
    s64 unk100;
};
/* GT4 port: the wing id is 64-bit; passing it as int dropped the table in its high word */
extern "C" void func_00446EF8(s64 arg0, void *arg1);
extern "C" void func_00446F70(Obj *arg0, void *gt4_p1) {
    func_00446EF8(arg0->unk100, gt4_p1);
}
