extern unsigned char D_0064C1A0;
extern "C" void func_00539670(int, int, int, int, int, int, int, int);
extern "C" void func_00543BE0(int gt4_p0 = 0, int gt4_p1 = 0, int gt4_p2 = 0, int gt4_p3 = 0, int gt4_p4 = 0, int gt4_p5 = 0, int gt4_p6 = 0, int gt4_p7 = 0) {
    unsigned char *p = &D_0064C1A0;
    if (*p == 0) {
        *p = 1;
        return func_00539670(0x035D2325, 0, gt4_p2, gt4_p3, gt4_p4, gt4_p5, gt4_p6, gt4_p7);
    }
}
