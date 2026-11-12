extern int D_006504F8;
extern char SDDRV__VoiceSystem__master_[];

extern "C" void func_0055E5C8(...);
extern "C" float func_0055C5F0(void *p, float rate);
extern "C" void func_0055D380(...);
extern "C" void func_0055C2A8(...);
extern "C" void func_0055A4D8(...);
extern "C" void func_00559790(...);
extern "C" void func_0055EC60(...);

extern "C" void func_00559DB0(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    int *initialized = &D_006504F8;
    if (*initialized)
        return;
    *initialized = 1;
    func_0055E5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    func_0055C5F0(SDDRV__VoiceSystem__master_, 60.0f);
    func_0055D380(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    func_0055C2A8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    func_0055A4D8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    func_00559790(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    func_0055EC60(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
}
