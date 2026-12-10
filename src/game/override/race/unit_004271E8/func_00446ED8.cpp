#include "types.h"

struct Obj {
    char pad0[0xF0];
    s64 unkF0;
};
/* GT4 port: the wheel id is 64-bit; passing it as int dropped the table in its high word */
extern "C" void func_00446E60(s64 arg0, void *arg1);
extern "C" void func_00446ED8(Obj *arg0, void *gt4_p1) {
    func_00446E60(arg0->unkF0, gt4_p1);
}
