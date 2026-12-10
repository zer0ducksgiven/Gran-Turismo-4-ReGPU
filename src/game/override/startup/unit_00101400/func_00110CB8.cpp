#include "types.h"
struct E { char pad0[0x14]; unsigned char b14; };
struct Obj2 { char pad0[0x70]; void *f70; };
struct Self { char pad0[0x494]; s32 f494; };

extern "C" long long SPEC_DATABASE__RaceSpec__getCourseCode(void *a0);
extern "C" s32 SPEC_DATABASE__RaceSpec__getCourseType(void *a0);
/* GT4 port: func_00447F48 takes a 64-bit id (two stack words natively); an int id made it read the row pointer as the high word and write the row through a stray pointer */
extern "C" int func_00447F48(unsigned long long key, E *out);

extern "C" void func_00110CB8(Self *arg0, Obj2 *arg1) {
    s32 s0 = (SPEC_DATABASE__RaceSpec__getCourseType(arg1->f70) == 0);
    struct { E v; char pad[64]; } e__gt4buf; /* GT4 port: func_00447F48 writes a 0x20-byte course row; E alone is 0x15 bytes */
    E &e = e__gt4buf.v;
    func_00447F48(SPEC_DATABASE__RaceSpec__getCourseCode(arg1->f70), &e);
    arg0->f494 = (e.b14 == 0) ? 0 : s0;
}
