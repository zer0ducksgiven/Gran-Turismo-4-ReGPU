typedef float f32;
typedef int s32;
typedef unsigned int u32;

extern "C" s32 func_0049B4C0(u32 which, f32 arg0, f32 arg1, f32 arg2, f32 arg3);

/* MIPS: a0 (which) is passed straight through to func_0049B4C0; f12..f14 are the xyz, f15 = 1.0f */
extern "C" s32 func_0049B4A0(u32 which, f32 arg0, f32 arg1, f32 arg2) {
    return func_0049B4C0(which, arg0, arg1, arg2, 1.0f);
}
