/* GT4 port: the stream passes through to HScopePath::read in a1; the decomp dropped it. */
typedef int s32;
extern "C" s32 HIO__operator_shr(s32, s32);
extern "C" void HScopePath__read(s32, s32);
extern "C" void mVariablePush__read(s32 arg0, s32 arg1) {
    HScopePath__read(arg0 + 8, arg1);
    HIO__operator_shr(arg1, arg0 + 0x18);
}
