// IPU setup and its interrupt handler (libmpeg), written from the EE code: neither had compilable
// decomp source and both linked as stubs. The register accesses go to the trapped IPU pages
// (src/hal/ipu.cpp).
#include <stdint.h>

#define IPU_CMD (*(volatile uint32_t *)(uintptr_t)0x10002000)
#define IPU_CTRL (*(volatile uint32_t *)(uintptr_t)0x10002010)
#define IPU_IN ((volatile uint32_t *)(uintptr_t)0x10007010)

int func_005AEB68(int thread);
void func_0054D3A8(void);
void func_0054D470(void);
void func_0054D530(int x, int y);

static void Wait(void)
{
    while ((int32_t)IPU_CTRL < 0)
        ;
}

// the IPU interrupt: wakes the decoder thread on an end code (ECD)
int ipu_handler(int cause, int thread) __asm__("_func_0054D070");
int ipu_handler(int cause, int thread)
{
    (void)cause;
    if (IPU_CTRL & 0x4000)
        func_005AEB68(thread);
    return 0;
}

void ipu_setup(void) __asm__("_func_0054D0F0");
void ipu_setup(void)
{
    IPU_CTRL = 0x40000000; // reset
    Wait();
    IPU_CMD = 0; // BCLR
    Wait();
    func_0054D3A8();
    func_0054D470();
    // SETVQ: the 16-entry colour table, two qwords through the input FIFO
    const volatile uint32_t *clut = (const volatile uint32_t *)(uintptr_t)0x0064C460;
    for (int q = 0; q < 2; q++)
        for (int i = 0; i < 4; i++)
            IPU_IN[i] = clut[q * 4 + i];
    IPU_CMD = 0x60000000;
    Wait();
    func_0054D530(0, 0);
    IPU_CTRL = 0x40000000;
    Wait();
    IPU_CMD = 0;
    Wait();
}
