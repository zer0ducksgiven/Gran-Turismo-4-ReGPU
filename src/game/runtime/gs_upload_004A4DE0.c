// func_004A4DE0: appends a GS image upload (host -> local) to the DMA packet whose write pointer sits
// at scratchpad 0x700021F8: a cnt tag carrying the BITBLTBUF/TRXPOS/TRXREG/TRXDIR A+D setup
// (func_004A4CF0), then per chunk of at most 0x7FF8 qwords a GIF IMAGE tag (EOP on the last) and a
// ref tag pointing at the pixels. The qword total is added to the counter at 0x7000302C.
// Written from the EE code; it had no decomp source and linked as a stub (movie frames stayed black).
#include <stdint.h>

int func_004A4CF0(void *out, void *hdr, int x, int y, int w, int h);

void gs_upload(uint32_t base, uint32_t psm, int bw, int x, int y, int w, int h, uint32_t src) __asm__("_func_004A4DE0");
void gs_upload(uint32_t base, uint32_t psm, int bw, int x, int y, int w, int h, uint32_t src)
{
    volatile uint32_t *const wp = (volatile uint32_t *)(uintptr_t)0x700021F8u;
    volatile uint32_t *const total = (volatile uint32_t *)(uintptr_t)0x7000302Cu;
    uint32_t hdr = ((base >> 6) & 0xFFFF) | (((uint32_t)(bw >> 6) & 0xFF) << 16) | (psm << 24);
    uint32_t p = *wp;
    int n = func_004A4CF0((void *)(uintptr_t)(p + 0x10), &hdr, x, y, w, h);
    if (!n)
        return; // the EE code leaves the pointer as it was
    *total += n;
    uint32_t *q = (uint32_t *)(uintptr_t)p;
    q[0] = 0x10000006; q[1] = 0; q[2] = 0x11000000; q[3] = 0x51000006;
    p += 0x60;
    for (;;)
    {
        int c = n < 0x7FF9 ? n : 0x7FF8;
        n -= c;
        uint64_t *g = (uint64_t *)(uintptr_t)p;
        g[0] = (uint64_t)(uint32_t)c | (n ? (0x8000ull << 44) : 0x0800000000008000ull);
        g[1] = 0;
        p += 16;
        q = (uint32_t *)(uintptr_t)p;
        q[0] = (uint32_t)c | 0x30000000u; q[1] = src & 0x0FFFFFFFu; q[2] = 0; q[3] = (uint32_t)c | 0x51000000u;
        src += (uint32_t)c << 4;
        p += 16;
        if (!n)
            break;
        q = (uint32_t *)(uintptr_t)p;
        q[0] = 0x10000001; q[1] = 0; q[2] = 0; q[3] = 0x51000001;
        p += 16;
    }
    *wp = p;
}
