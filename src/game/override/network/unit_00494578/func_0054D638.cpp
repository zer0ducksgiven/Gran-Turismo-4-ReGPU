#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
typedef unsigned int u32;
struct State { int a, b, arg, c, dma, intc; };
extern State D_0086F610;
extern "C" int func_005AE780(void *);
extern "C" int func_0054D960(int, void *, void *);
extern "C" int func_0054D9A0(int, void *, void *);
typedef int (*Handler)(int, void *, void *);
extern "C" int func_005AD990(int, Handler, int, State *);
extern "C" int func_005AD9C0(int, Handler, int, State *);
extern "C" int func_005627D0(u32, u32);
#define DSTAT (((u32)gt4_ipu_rd(0x1000E010)))
extern "C" void func_0054D638(int arg) {
    char frame_[32];
    State *p = &D_0086F610;
    p->arg = arg;
    func_005AE780((void *)8);
    struct Status { u32 word; } old = { DSTAT };
    gt4_ipu_wr(0x1000E010, 8);
    (void)DSTAT;
    ((void)0);
    if (old.word & 0x80000) {
        gt4_ipu_wr(0x1000E010, 0x80000);
        (void)DSTAT;
    ((void)0);
    }
    Status old2 = { DSTAT };
    gt4_ipu_wr(0x1000E010, 16);
    (void)DSTAT;
    ((void)0);
    if (old2.word & 0x100000) {
        gt4_ipu_wr(0x1000E010, 0x100000);
        (void)DSTAT;
    ((void)0);
    }
    p->dma = func_005AD990(8, func_0054D960, 0, p);
    p->intc = func_005AD9C0(3, func_0054D9A0, 0, p);
    func_005627D0(8, 8);
}
