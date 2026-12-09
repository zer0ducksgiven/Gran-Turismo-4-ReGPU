#include "types.h"

struct Local {
    char pad[0x10];
    u8 unk10;
    char pad2[0x20 - 0x10 - 1];
};

/* GT4 port: func_00447F48 takes a 64-bit id (two stack words natively); an int id made it read the row pointer as the high word and write the row through a stray pointer */
extern "C" void func_00447F48(unsigned long long arg0, Local *arg1);

extern "C" u8 func_00448040(s32 arg0) {
    Local loc;
    func_00447F48((u32)arg0, &loc);
    return loc.unk10;
}
