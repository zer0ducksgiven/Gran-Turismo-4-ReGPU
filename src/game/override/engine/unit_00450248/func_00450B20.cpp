typedef int s32;

/* GT4 port: $a1/$a2 pass straight through to func_004586C0 (slot, size) */
extern s32 func_004586C0(s32 a, s32 which, s32 size);

s32 func_00450B20(s32 *arg0, int gt4_p1 = 0, int gt4_p2 = 0) {
    return func_004586C0(*arg0, gt4_p1, gt4_p2);
}
