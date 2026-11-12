/* GT4 port: the stream passes through to HScopePath::read in a1; the decomp dropped it. */
typedef int s32;
extern "C" void HScopePath__read(s32 arg0, s32 io);
extern "C" void mModuleDefine__read(s32 arg0, s32 io) {
    HScopePath__read(arg0 + 8, io);
}
