#include "types.h"

struct Local {
    char pad[0x10];
    u8 unk10;
    char pad2[0x20 - 0x10 - 1];
};

/* GT4 port: func_00447F48 takes a 64-bit id (two stack words natively); an int id made it read the row pointer as the high word and write the row through a stray pointer */
extern "C" void func_00447F48(unsigned long long arg0, Local *arg1);

/* GT4 port: the whole 64-bit id (the EE passes $a0 straight through) */
extern "C" u8 func_00448040(long long arg0) {
    struct { Local v; char pad[64]; } loc__gt4buf; /* GT4 port: room past the row */
    Local &loc = loc__gt4buf.v;
    func_00447F48((unsigned long long)arg0, &loc);
    return loc.unk10;
}
