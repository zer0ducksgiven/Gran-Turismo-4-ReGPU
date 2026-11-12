typedef int s32;

struct Obj {
    char pad0[0xC8];
    s32 unkC8;
};

extern "C" s32 func_0055F0A0(s32 arg0, int);

extern "C" s32 func_00612678(Obj *arg0, int gt4_p1 = 0) {
    return func_0055F0A0(arg0->unkC8, gt4_p1);
}
