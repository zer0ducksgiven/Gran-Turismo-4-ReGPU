/* PS2 SDK routines the Spec II build replaces as the retail build does (src/game/runtime/sdk_native.c,
 * src/game/override/runtime/unit_0059BE80/func_005AED18.c): they rest on EE hardware the port does
 * not model (the timers' counters and compare interrupts, DECI2, the CD's DMA). Spec II addresses. */
#include "../ee_ctx.h"

extern int gt4_syscall(int number, int a0, int a1, int a2, int a3);
extern void gt4_tty(const char *s, int len);
extern void gt4_dbg(const char *fmt, ...);
extern int gt4_cd_read_sectors(void *buf, unsigned lsn, unsigned bytes);
extern uint64_t gt4s_bus_cycles(void); /* specii_game.cpp: 147.456 MHz, from the host clock */

/* callbacks the kernel calls at runtime addresses that have no game code (rt/specii_rt.c) */
#define RT_CB_DELAY 0xFFF00000u

/* 0x005E4958 / 0x005E49A8 GetSystemTime (retail 0x005B8400 / 0x005B8450): bus cycles, 64 bit in v0 */
void f_005E4958(EeCtx *c) { GP(2) = gt4s_bus_cycles(); }
void f_005E49A8(EeCtx *c) { GP(2) = gt4s_bus_cycles(); }

/* 0x005DB580 (retail 0x005AF1C0): the TTY over DECI2: to gt4.log; returns the bytes taken */
void f_005DB580(EeCtx *c)
{
    const int len = (int)G32(5);
    if (len > 0)
        gt4_tty((const char *)E_PTR(G32(4)), len);
    GP(2) = SX((uint32_t)len);
}

/* 0x005BDB78 sceCdInit(mode) (retail 0x00580CD8): the native CD/DVD server is always ready */
void f_005BDB78(EeCtx *c) { GP(2) = 1; }

/* 0x00512318 (buf, lsn, bytes) (retail 0x00548640): disc sectors for the game's ISO 9660 reader */
void f_00512318(EeCtx *c) { GP(2) = SX((uint32_t)gt4_cd_read_sectors(E_PTR(G32(4)), G32(5), G32(6))); }

/* 0x005DB0D8 DelayThread(microseconds) (retail 0x005AED18): on the EE an alarm of libkernel's software
   timer (EE timer 3 compare interrupts) signals a temporary semaphore. The kernel's SetAlarm (in hsync
   lines, from the host timer thread) signals it here, re-armed past its 16-bit range. */
void f_005DB0D8(EeCtx *c)
{
    uint32_t param[6] = { 0, 1, 0, 0, 0, 0 }; /* count, max 1, initial 0 */
    uint64_t hsyncs = (uint64_t)G32(4) * 1573426u / 100000000u; /* 15734.26 Hz */
    /* the parameter block must be guest-addressable: it is on the host stack, which is (32-bit process) */
    const int sema = gt4_syscall(0x40, (int)(uintptr_t)param, 0, 0, 0);
    if (sema < 0) {
        GP(2) = SX(0x80008003u);
        return;
    }
    if (!hsyncs)
        hsyncs = 1;
    while (hsyncs) {
        const uint32_t chunk = hsyncs > 0xFFFF ? 0xFFFF : (uint32_t)hsyncs;
        hsyncs -= chunk;
        const int alarm = gt4_syscall(0x18, (int)chunk, (int)RT_CB_DELAY, sema, 0);
        if (alarm < 0) {
            gt4_syscall(0x41, sema, 0, 0, 0);
            GP(2) = SX((uint32_t)alarm);
            return;
        }
        gt4_syscall(0x44, sema, 0, 0, 0); /* WaitSema */
    }
    gt4_syscall(0x41, sema, 0, 0, 0);
    GP(2) = 0;
}

/* runtime callbacks (gt4s_call_miss): 1 when target was one */
int gt4s_rt_callback(EeCtx *c, uint32_t target)
{
    if (target == RT_CB_DELAY) { /* alarm (id, time, semaphore) */
        gt4_syscall(0x43, (int)G32(6), 0, 0, 0); /* iSignalSema */
        GP(2) = 0;
        return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------------------- setjmp / longjmp */
/* Host buffers for the guest jmp_bufs that translated setjmp calls registered (tools/recomp_full.py
   SETJMP_ADDRS). A buffer is keyed by its guest address; a slot is reused when that address takes
   setjmp again. */
#define SJ_SLOTS 256
static struct { uint32_t guest; void *buf[5]; } g_sj[SJ_SLOTS];
static volatile long g_sj_n, g_sj_lock;

void **gt4s_sj_buf(uint32_t guest_buf)
{
    while (__atomic_exchange_n(&g_sj_lock, 1, __ATOMIC_ACQUIRE))
        ;
    long i = 0;
    while (i < g_sj_n && g_sj[i].guest != guest_buf)
        i++;
    if (i == g_sj_n) {
        if (g_sj_n < SJ_SLOTS)
            g_sj_n++;
        else
            i = (long)(guest_buf >> 4) % SJ_SLOTS; /* full: overwrite one (logged once) */
        g_sj[i].guest = guest_buf;
    }
    __atomic_store_n(&g_sj_lock, 0, __ATOMIC_RELEASE);
    return g_sj[i].buf;
}

extern void f_005D6EF0_t(EeCtx *restrict c);
void f_005D6EF0(EeCtx *restrict c)
{
    const uint32_t jb = G32(4);
    f_005D6EF0_t(c); /* s0-s8, sp, gp, ra from the jmp_buf; v0 = value (1 for 0) */
    for (long i = 0; i < g_sj_n; i++)
        if (g_sj[i].guest == jb)
            __builtin_longjmp(g_sj[i].buf, 1);
    gt4_dbg("specii: longjmp to %08X, which no translated setjmp registered (ra %08X)", jb, G32(31));
}
