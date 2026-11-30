typedef int s32;

// MIPS: a0 = *a0 + 0x600, then a tail call with a1, f12 and f13 untouched (callers pass 0.0f, 0.0f).
extern float func_0036A578(s32 a, int, float, float);

float func_00364D00(s32 *arg0, int gt4_p1, float a, float b) {
    return func_0036A578(*arg0 + 0x600, gt4_p1, a, b);
}
