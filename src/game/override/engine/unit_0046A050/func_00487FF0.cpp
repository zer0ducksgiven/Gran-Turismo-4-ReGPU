#include "types.h"

extern "C" void func_00487F68(void *out, f32 x, f32 y);
extern "C" void func_0048D510(void *arg0, void *arg1);

/* port: the MIPS hands f12..f13 (the angles) untouched to func_00487F68, which builds the
   rotation into the stack buffer; the decomp dropped them (tools/check_float_passthrough_sig.py) */
extern "C" void func_00487FF0(void *arg0, f32 x, f32 y) {
    char buf[0x10] __attribute__((aligned(16)));
    func_00487F68(buf, x, y);
    func_0048D510(arg0, buf);
}
