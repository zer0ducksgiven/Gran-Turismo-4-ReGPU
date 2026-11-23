/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef float f32;

/* MIPS: ints go a0..t3 then 8-byte stack slots (sp40/sp48 at 0x40/0x48), the four floats are f12..f15 (only f13 = fp1 is read).
 * The caller (func_00410880) declares the floats in 2nd..5th position, so the native stack layout follows that order. */
extern "C" void func_0040F850(int p0, f32 fp0, f32 fp1, f32 fp2, f32 fp3, int p1, f32 *p2, f32 *p3, int *p4, f32 *p5, f32 *p6, f32 *p7, int p8, int p9, int p10, int p11, int p12, int p13, int p14, int p15, int *sp40, int *sp48) {
    f32 temp;
    f32 zero;

    *p5 += fp1;
    *sp40 = 0;
    temp = *p5;
    *p2 = temp;
    *p3 = temp;
    *p4 = 0;
    zero = *(f32 *)p4;
    *p7 = zero;
    *p6 = zero;
}
