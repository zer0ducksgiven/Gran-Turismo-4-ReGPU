#include "types.h"

extern "C" void func_00460220(const char *name, unsigned select, float volume, int mode);

// MIPS: a0,a1,a2 pass straight through to func_00460220, f12 unused, f13 -> its f12
extern "C" void func_004602A8(const char *a0, unsigned a1, int a2, f32 fparg0, f32 fparg1) {
    func_00460220(a0, a1, fparg1, a2);
}
