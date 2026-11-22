#include "types.h"

extern "C" void func_00488418(void *out, f32 x, f32 y, f32 z);
extern "C" void func_0048D510(void *arg0, void *arg1);

/* port: the MIPS hands f12..f14 (the angles) untouched to func_00488418, which builds the
   rotation into the stack buffer; the decomp dropped them (tools/check_float_passthrough_sig.py) */
extern "C" void func_004884F0(void *arg0, f32 x, f32 y, f32 z) {
    char buf[0x10] __attribute__((aligned(16)));
    func_00488418(buf, x, y, z);
    func_0048D510(arg0, buf);
}
