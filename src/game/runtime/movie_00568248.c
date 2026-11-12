// func_00568248 (libmpeg): runs one IPU decode command for a block request synchronously. It sets
// IPU_CTRL from the request, starts the FROM_IPU DMA (0x30 qwords to req[0]), issues the command and
// polls until the IPU is idle, refilling the input whenever the FIFO runs dry. Returns 2 when the
// request has neither command bit, 1 when CTRL bit 0x8000 is set, 3 on an end code, else 0.
#include <stdint.h>

unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int); /* src/hal/ipu.cpp: no access trap */
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define IPU_CMD gt4_ipu_rd(0x10002000)
#define IPU_CTRL gt4_ipu_rd(0x10002010)
#define IPU_BP gt4_ipu_rd(0x10002020)
#define D_ENABLER REG(0x1000F520)
#define D_ENABLEW REG(0x1000F590)

int func_005B72A8();
int func_005B72F8();
void func_0054D5C8();
void func_0054D888();

int movie_block_request(int32_t *req) __asm__("_func_00568248");
int movie_block_request(int32_t *req)
{
    uint32_t flags = (uint32_t)req[1];
    uint32_t idec = flags & 1; // command 0x28000000 instead of 0x20000000
    if (!idec && !(flags & 2))
        return 2;

    uint32_t ctrl = ((uint32_t)req[2] << 24) & 0x07000000;
    if (req[5])
        ctrl |= 0x100000;
    ctrl |= ((uint32_t)req[6] << 16) & 0x30000;
    if (req[7])
        ctrl |= 0x200000;
    if (req[8])
        ctrl |= 0x400000;
    func_0054D5C8();
    gt4_ipu_wr(0x10002010, ctrl);

    uint32_t cmd = idec ? 0x28000000 : 0x20000000;
    if (req[9])
        cmd |= 0x04000000;
    cmd |= ((uint32_t)req[4] << 16) & 0x1F0000;
    if (req[3])
        cmd |= 0x02000000;

    gt4_ipu_wr(0x1000B010, ((uint32_t)req[0] & 0x0FFFFFFF) | 0x80000000);
    gt4_ipu_wr(0x1000B020, 0x30);
    while ((int32_t)IPU_CTRL < 0)
        ;
    func_005B72A8();
    uint32_t en = D_ENABLER;
    D_ENABLEW = en | 0x10000;
    (void)D_ENABLEW;
    gt4_ipu_wr(0x1000B000, gt4_ipu_rd(0x1000B000) | (0x100));
    (void)gt4_ipu_rd(0x1000B000);
    D_ENABLEW = en & 0xFFFEFFFF;
    (void)D_ENABLEW;
    func_005B72F8();
    gt4_ipu_wr(0x10002000, cmd);

    int32_t tries = 0x3D0900;
    if ((int32_t)IPU_CTRL < 0)
    {
        tries = 0x3D08FF;
        for (;;)
        {
            if (((IPU_BP >> 8) & 0xF) == 0) // input FIFO empty
                func_0054D888();
            if ((int32_t)IPU_CTRL >= 0)
                break;
            if (--tries <= 0)
                break;
        }
    }
    if (tries == 0)
        (void)IPU_CTRL;
    // The EE then spins on bc0f until the DMAC reports the channels done. Host DMA completes
    // synchronously, so there is nothing to wait for.

    uint32_t s = IPU_CTRL;
    if (s & 0x8000)
        return 1;
    return (s & 0x4000) ? 3 : 0;
}
