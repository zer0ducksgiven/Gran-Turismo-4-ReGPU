#include "types.h"

extern "C" void *func_00447E18(void *);
extern "C" s64 func_00447BB8(void *); // MIPS: v0 is the full 64-bit row id
extern "C" s32 SPEC_DATABASE__GetCarNameInfo(s64, void *); // MIPS: a0 is the 64-bit row id passed straight from v0

extern "C" s32 func_004480D8(void *key, void *out) {
    void *p = func_00447E18(key);
    if (p == 0)
        return 0;
    return SPEC_DATABASE__GetCarNameInfo(func_00447BB8(p), out);
}
