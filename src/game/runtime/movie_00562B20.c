// func_00562B20 (libmpeg): starts a decode of `mbCount` macroblocks. It points the TO_IPU DMA (ch4)
// at the bitstream `src`, the FROM_IPU DMA (ch3) at the output `dst`, starts both with the DMAC
// held off through D_ENABLEW, and then issues the IPU command 0x70000000 | (mbCount & 0x7FF).
#include <stdint.h>

unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int); /* src/hal/ipu.cpp: no access trap */
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define IPU_CMD gt4_ipu_rd(0x10002000)
#define IPU_CTRL gt4_ipu_rd(0x10002010)
#define D_ENABLER REG(0x1000F520)
#define D_ENABLEW REG(0x1000F590)

void func_00562D58(uint32_t bp);
void func_005ADF20(int mode);
int func_005B72A8();
int func_005B72F8();
void func_0054DA18();
void func_0054DAB8();

// sets STR in the channel control register `chcr` while the DMAC is suspended
static void Start(uint32_t chcr)
{
    func_005B72A8();
    uint32_t en = D_ENABLER;
    D_ENABLEW = en | 0x10000;
    (void)D_ENABLEW;
    gt4_ipu_wr(chcr, gt4_ipu_rd(chcr) | (0x100));
    (void)gt4_ipu_rd(chcr);
    D_ENABLEW = en & 0xFFFEFFFF;
    (void)D_ENABLEW;
    func_005B72F8();
}

void movie_decode_start(uint32_t dst, uint32_t src, uint32_t mbCount) __asm__("_func_00562B20");
void movie_decode_start(uint32_t dst, uint32_t src, uint32_t mbCount)
{
    uint32_t cmd = (mbCount & 0x7FF) | 0x70000000;
    func_00562D58(0);
    gt4_ipu_wr(0x1000B400, gt4_ipu_rd(0x1000B400) & (~0xCu));
    gt4_ipu_wr(0x1000B410, src & 0x0FFFFFFF);
    gt4_ipu_wr(0x1000B420, (mbCount * 384) >> 4);
    while ((int32_t)IPU_CTRL < 0)
        ;
    func_005ADF20(0); // FlushCache
    Start(0x1000B400);
    gt4_ipu_wr(0x1000B010, dst & 0x0FFFFFFF);
    gt4_ipu_wr(0x1000B020, (mbCount << 10) >> 4);
    func_0054DA18();
    Start(0x1000B000);
    gt4_ipu_wr(0x10002000, cmd);
    func_0054DAB8();
}
