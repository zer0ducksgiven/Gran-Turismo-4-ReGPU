#include "types.h"
/* GT4 port: (this, a1 = mode, f12 = step), each passed through to the two setters */
extern "C" void func_00397A00(void *, s32, f32);
extern "C" void func_00397A20(void *, s32, f32);
struct func_003974D8_arg0 {
    char pad0[0x4];
    void *unk4;
    char pad8[0xC];
    void *unk14;
    char pad18[0xC];
    void *unk24;
    char pad28[0x2C];
    void *unk54;
    void *unk58;
    char pad5C[0x1C];
    void *unk78;
};
extern "C" void func_003974D8(struct func_003974D8_arg0 *arg0, s32 arg1, f32 fparg0) {
    func_00397A00(arg0->unk4, arg1, fparg0);
    func_00397A00(arg0->unk54, arg1, fparg0);
    func_00397A00(arg0->unk58, arg1, fparg0);
    func_00397A00(arg0->unk14, arg1, fparg0);
    func_00397A00(arg0->unk24, arg1, fparg0);
    func_00397A20(arg0->unk78, arg1, fparg0);
}
