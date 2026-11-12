/* GT4 port: a1, a2 and f12 pass straight through to func_00498F88 (cell, t in f12, a1, a2) on
   the EE; written out here in the native order */
typedef int s32;
struct SomeStruct {
    char pad[0x1C];
    s32 unk1C;
};
extern "C" void func_00498F88(s32, float, int, int);
extern "C" void func_004504C8(struct SomeStruct *arg0, int a1, int a2, float t) {
    if (arg0 != 0 && arg0->unk1C != 0)
        func_00498F88(arg0->unk1C, t, a1, a2);
}
