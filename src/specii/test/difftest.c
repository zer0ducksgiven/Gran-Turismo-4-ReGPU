/* difftest.c: harness of tools/specii_difftest.py (adversarial differential test of tools/recomp_full.py).
 *
 * Runs translated Spec II functions on the cases the script generated and writes the final state back
 * for comparison with the script's reference interpreter (tools/specii_refcpu.py).  Built for x86-64
 * Windows without a CRT: the guest map needs the low 32 MB of the address space, which a 64-bit process
 * has free (a 32-bit process has its stack and heap there; see the script's notes).
 *
 *   difftest.exe image.bin cases.bin results.bin [first [count]]
 *
 * Guest memory (allocated at its own addresses):
 *   0x00020000..0x02000000  RAM, the image at its addresses (write-watched, restored after every case)
 *   0x70000000..+0x4000     scratchpad
 *   0x11004000..+0x1000     VU0 data memory
 * A case fills windows with a PRNG pattern (gen_word below; the script has the same generator):
 *   DATA   0x01F00000, 0x8000 bytes      STACK  0x01F40000, 0x4000 bytes
 *   SPAD (flag 1), VUM (flag 2)
 * Result records are appended to results.bin and flushed after every case, so the script finds the case
 * a hang or crash happened in. */
#include "../ee_ctx.h"

#ifdef _WIN64
#define WINAPI_
#else
#define WINAPI_ __attribute__((stdcall))
#endif
typedef void *HANDLE;
typedef unsigned long DWORD;
#define DLL __declspec(dllimport) WINAPI_
DLL void *VirtualAlloc(void *, size_t, DWORD, DWORD);
DLL DWORD GetWriteWatch(DWORD, void *, size_t, void **, size_t *, DWORD *);
DLL HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DLL int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
DLL int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DLL DWORD GetFileSize(HANDLE, DWORD *);
DLL int CloseHandle(HANDLE);
DLL int FlushFileBuffers(HANDLE);
DLL void ExitProcess(unsigned);
DLL const char *GetCommandLineA(void);
DLL void *AddVectoredExceptionHandler(unsigned long, void *);
DLL HANDLE GetStdHandle(DWORD);
DLL DWORD SetFilePointer(HANDLE, long, long *, DWORD);
#ifndef _WIN64
DLL int CreateProcessA(const char *, char *, void *, void *, int, DWORD, void *, const char *, void *, void *);
DLL void *VirtualAllocEx(HANDLE, void *, size_t, DWORD, DWORD);
DLL DWORD ResumeThread(HANDLE);
DLL DWORD WaitForSingleObject(HANDLE, DWORD);
DLL int GetExitCodeProcess(HANDLE, DWORD *);
DLL int SetEnvironmentVariableA(const char *, const char *);
DLL DWORD GetEnvironmentVariableA(const char *, char *, DWORD);
#endif

#pragma clang optimize off
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int v, size_t n) { char *a = d; while (n--) *a++ = (char)v; return d; }
void *memmove(void *d, const void *s, size_t n) { char *a = d; const char *b = s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } return d; }
int _fltused;
int memcmp(const void *x, const void *y, size_t n) { const unsigned char *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
#pragma clang optimize on

#ifdef _WIN64
#define RAM_LO 0x20000u
#else
#define RAM_LO 0x400000u   /* a suspended 32-bit child already holds 0x10000-0x400000 (stack, heap, NLS): guest data below is unmappable */
#endif
#define RAM_HI 0x2000000u
#define DATA_BASE 0x1F00000u
#define DATA_N 0x8000u
#define STACK_BASE 0x1F40000u
#define STACK_N 0x4000u
#define SPAD_BASE 0x70000000u
#define SPAD_N 0x4000u
#define VUM_BASE 0x11004000u
#define VUM_N 0x1000u
#define PTR_LO 0x1F01000u
#define PTR_SPAN 0x6000u
#define MAX_DIFF 2000000

#pragma pack(push, 1)
typedef struct {
    uint32_t addr, seed, flags, pad;
    uint64_t gpr[32], up[32];
    uint32_t f[32], facc, fcr31;
    uint64_t hi, lo, hi1, lo1;
    uint32_t sa, pad2;
    uint32_t vf[32][4], vacc[4], vq, vi_i, vr, pad3, vi[32];
} Case;
typedef struct {
    uint32_t status, ndiff;
    uint64_t gpr[32], up[32];
    uint32_t f[32], facc, fcr31;
    uint64_t hi, lo, hi1, lo1;
    uint32_t sa, pad2;
    uint32_t vf[32][4], vacc[4], vq, vi_i, vr, pad3, vi[32];
} Res;
#pragma pack(pop)

static void *jb[5];
static volatile uint32_t g_status;   /* 0 ok, 1 access violation, 2 hook (syscall/unhandled/...), 3 call miss/bad jump */
static volatile uint32_t g_info;
static EeCtx ctx;

__attribute__((noinline)) static uint32_t run_guarded(uint32_t addr)
{
    g_status = 0;
    if (!__builtin_setjmp(jb)) gt4s_call(&ctx, addr);
    return g_status;
}
static void bail(uint32_t s, uint32_t info) { g_status = s; g_info = info; __builtin_longjmp(jb, 1); }
void gt4s_call_miss(EeCtx *c, uint32_t t) { (void)c; bail(3, t); }
void gt4s_bad_jump(EeCtx *c, uint32_t pc, uint32_t t) { (void)c; (void)pc; bail(3, t); }
void gt4s_syscall(EeCtx *c, uint32_t code) { (void)c; bail(2, code); }
void gt4s_trap(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)w; bail(2, pc); }
void gt4s_unhandled(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)w; bail(2, pc); }
uint32_t gt4s_mfc0(EeCtx *c, uint32_t r) { (void)c; bail(2, r); return 0; }
void gt4s_mtc0(EeCtx *c, uint32_t r, uint32_t v) { (void)c; (void)v; bail(2, r); }
void gt4s_cop0(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)w; bail(2, pc); }
void gt4s_vcallms(EeCtx *c, uint32_t a) { (void)c; bail(2, a); }

typedef struct { DWORD code; DWORD flags; void *rec; void *addr; DWORD np; uintptr_t info[15]; } ExcRec;
typedef struct { ExcRec *rec; void *ctxrec; } ExcPtrs;
static long WINAPI_ veh(ExcPtrs *p)
{
    if (p->rec->code == 0xC0000005u) bail(1, (uint32_t)p->rec->info[1]);   /* the faulting data address */
    return 0;
}

static uint32_t rng;
static uint32_t xs(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t gen_word(void)
{
    uint32_t r = xs(), v = xs();
    switch (r & 7) {
    case 0: case 1: return v & 0xFF;
    case 2: return PTR_LO + ((v % PTR_SPAN) & ~3u);
    case 3: return (v & 0x80000000u) | ((118u + ((v >> 23) & 0xFF) % 24u) << 23) | (v & 0x7FFFFF);
    case 4: return 0;
    case 5: return v;
    case 6: return (uint32_t)(-(int32_t)(v & 0xFF));
    default: return PTR_LO + ((v % PTR_SPAN) & ~15u);
    }
}
static void fill(uint32_t seed, uint32_t *dst, uint32_t *dst2, uint32_t nbytes)
{
    rng = seed ? seed : 1;
    for (uint32_t i = 0; i < nbytes / 4; i++) { uint32_t v = gen_word(); dst[i] = v; if (dst2) dst2[i] = v; }
}

static const char *arg(const char *p, char *out)
{
    while (*p == ' ') p++;
    if (*p == '"') { p++; while (*p && *p != '"') *out++ = *p++; if (*p) p++; }
    else while (*p && *p != ' ') *out++ = *p++;
    *out = 0;
    return p;
}
static uint32_t atou(const char *s) { uint32_t v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }

static void *readfile(const char *name, DWORD *size)
{
    HANDLE h = CreateFileA(name, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (HANDLE)-1) ExitProcess(10);
    *size = GetFileSize(h, 0);
    void *buf = VirtualAlloc(0, *size ? *size : 1, 0x3000, 4);
    DWORD got = 0;
    if (!ReadFile(h, buf, *size, &got, 0) || got != *size) ExitProcess(11);
    CloseHandle(h);
    return buf;
}

void difftest_main(void)
{
    char p1[260], p2[260], p3[260], a4[16], a5[16];
    const char *cl = GetCommandLineA();
    char skip[260];
    cl = arg(cl, skip); cl = arg(cl, p1); cl = arg(cl, p2); cl = arg(cl, p3); cl = arg(cl, a4); cl = arg(cl, a5);
    uint32_t first = atou(a4), count = a5[0] ? atou(a5) : 0xFFFFFFFFu;
    DWORD isz, csz;
#ifdef _WIN64
    uint8_t *mem = VirtualAlloc((void *)(uintptr_t)RAM_LO, RAM_HI - RAM_LO, 0x3000 | 0x200000, 4);
    uint8_t *spad = VirtualAlloc((void *)(uintptr_t)SPAD_BASE, SPAD_N, 0x3000, 4);
    uint8_t *vumbase = VirtualAlloc((void *)(uintptr_t)(VUM_BASE & ~0xFFFFu), 0x10000, 0x3000, 4);
#else
    /* a 32-bit process has its stack, heap and NLS tables across 0x100000-0x2000000 by the time main runs
       (the retail port's relaunch, src/hal/memory.cpp): start this exe again suspended, map the guest
       regions into the child at their addresses, then resume it.  The child finds them in place. */
    char envv[4];
    if (!GetEnvironmentVariableA("GT4_DT_CHILD", envv, sizeof envv)) {
        static char si[68]; static uint32_t pi[4];
        char cmd[1024]; const char *src = GetCommandLineA(); int n = 0;
        while (src[n] && n < 1000) { cmd[n] = src[n]; n++; }
        cmd[n] = 0;
        *(uint32_t *)si = 68;
        SetEnvironmentVariableA("GT4_DT_CHILD", "1");
        if (!CreateProcessA(0, cmd, 0, 0, 0, 4 /* CREATE_SUSPENDED */, 0, 0, si, pi)) ExitProcess(30);
        HANDLE hp = (HANDLE)(uintptr_t)pi[0], ht = (HANDLE)(uintptr_t)pi[1];
        if (VirtualAllocEx(hp, (void *)(uintptr_t)RAM_LO, RAM_HI - RAM_LO, 0x3000 | 0x200000, 4) != (void *)(uintptr_t)RAM_LO) ExitProcess(31);
        if (VirtualAllocEx(hp, (void *)(uintptr_t)SPAD_BASE, SPAD_N, 0x3000, 4) != (void *)(uintptr_t)SPAD_BASE) ExitProcess(32);
        if (VirtualAllocEx(hp, (void *)(uintptr_t)(VUM_BASE & ~0xFFFFu), 0x10000, 0x3000, 4) != (void *)(uintptr_t)(VUM_BASE & ~0xFFFFu)) ExitProcess(33);
        ResumeThread(ht);
        WaitForSingleObject(hp, 0xFFFFFFFFu);
        DWORD code = 99;
        GetExitCodeProcess(hp, &code);
        ExitProcess(code);
    }
    uint8_t *mem = (uint8_t *)(uintptr_t)RAM_LO;
    uint8_t *spad = (uint8_t *)(uintptr_t)SPAD_BASE;
    uint8_t *vumbase = (uint8_t *)(uintptr_t)(VUM_BASE & ~0xFFFFu);
#endif
    uint8_t *vum = vumbase + (VUM_BASE & 0xFFFF);
    if (mem != (uint8_t *)(uintptr_t)RAM_LO) ExitProcess(20);
    if (spad != (uint8_t *)(uintptr_t)SPAD_BASE) ExitProcess(21);
    if (vumbase != (uint8_t *)(uintptr_t)(VUM_BASE & ~0xFFFFu)) ExitProcess(22);
    uint8_t *image = readfile(p1, &isz);
    uint8_t *cases = readfile(p2, &csz);
    uint8_t *init = VirtualAlloc(0, RAM_HI - RAM_LO, 0x3000, 4);
    uint8_t *sinit = VirtualAlloc(0, SPAD_N, 0x3000, 4);
    uint8_t *vinit = VirtualAlloc(0, VUM_N, 0x3000, 4);
    DWORD n_img = isz > RAM_LO ? (isz > RAM_HI ? RAM_HI : isz) - RAM_LO : 0;
    memcpy(init, image + RAM_LO, n_img);
    memcpy(mem, init, RAM_HI - RAM_LO);
    AddVectoredExceptionHandler(1, (void *)veh);
    uint32_t n = *(uint32_t *)cases;
    const Case *cs = (const Case *)(cases + 4);
    HANDLE ho = CreateFileA(p3, 0x40000000u, 0, 0, first ? 4 : 2, 0x80, 0);   /* OPEN_ALWAYS / CREATE_ALWAYS */
    if (ho == (HANDLE)-1) ExitProcess(13);
    if (first) SetFilePointer(ho, 0, 0, 2);
    static void *pages[8300];
    uint8_t *outbuf = VirtualAlloc(0, sizeof(Res) + 8u * (MAX_DIFF + 2 * 4096) + 64, 0x3000, 4);
    for (uint32_t i = first; i < n && i < first + count; i++) {
        const Case *k = &cs[i];
        fill(k->seed, (uint32_t *)(uintptr_t)DATA_BASE, (uint32_t *)(init + DATA_BASE - RAM_LO), DATA_N);
        fill(k->seed ^ 0x9E3779B9u, (uint32_t *)(uintptr_t)STACK_BASE, (uint32_t *)(init + STACK_BASE - RAM_LO), STACK_N);
        if (k->flags & 1) fill(k->seed ^ 0x85EBCA6Bu, (uint32_t *)spad, (uint32_t *)sinit, SPAD_N);
        else { memset(spad, 0, SPAD_N); memset(sinit, 0, SPAD_N); }
        if (k->flags & 2) fill(k->seed ^ 0xC2B2AE35u, (uint32_t *)vum, (uint32_t *)vinit, VUM_N);
        else { memset(vum, 0, VUM_N); memset(vinit, 0, VUM_N); }
        size_t cnt = 8300; DWORD gran;
        GetWriteWatch(1, mem, RAM_HI - RAM_LO, pages, &cnt, &gran);   /* reset */
        memset(&ctx, 0, sizeof ctx);
        for (int r = 0; r < 32; r++) { ctx.gpr[r].d[0] = k->gpr[r]; ctx.gpr[r].d[1] = k->up[r]; ctx.f[r] = k->f[r]; }
        ctx.gpr[0].d[0] = 0; ctx.gpr[0].d[1] = 0;
        ctx.facc = k->facc; ctx.fcr31 = k->fcr31 & ~0x800000u; ctx.fpcond = (k->fcr31 >> 23) & 1;
        ctx.hi = k->hi; ctx.lo = k->lo; ctx.hi1 = k->hi1; ctx.lo1 = k->lo1; ctx.sa = k->sa;
        for (int r = 0; r < 32; r++) { for (int l = 0; l < 4; l++) ctx.vf[r].u[l] = k->vf[r][l]; ctx.vi[r] = k->vi[r]; }
        for (int l = 0; l < 4; l++) ctx.vacc.u[l] = k->vacc[l];
        __builtin_memcpy(&ctx.vq, &k->vq, 4); __builtin_memcpy(&ctx.vi_i, &k->vi_i, 4);
        ctx.vr = k->vr;
        uint32_t st = run_guarded(k->addr);
        Res res;
        memset(&res, 0, sizeof res);
        res.status = st;
        for (int r = 0; r < 32; r++) { res.gpr[r] = ctx.gpr[r].d[0]; res.up[r] = ctx.gpr[r].d[1]; res.f[r] = ctx.f[r]; }
        res.facc = ctx.facc; res.fcr31 = (ctx.fcr31 & ~0x800000u) | (ctx.fpcond << 23);
        res.hi = ctx.hi; res.lo = ctx.lo; res.hi1 = ctx.hi1; res.lo1 = ctx.lo1; res.sa = ctx.sa;
        for (int r = 0; r < 32; r++) { for (int l = 0; l < 4; l++) res.vf[r][l] = ctx.vf[r].u[l]; res.vi[r] = ctx.vi[r]; }
        for (int l = 0; l < 4; l++) res.vacc[l] = ctx.vacc.u[l];
        __builtin_memcpy(&res.vq, &ctx.vq, 4); __builtin_memcpy(&res.vi_i, &ctx.vi_i, 4);
        res.vr = ctx.vr;
        res.pad3 = g_info;
        cnt = 8300;
        GetWriteWatch(1, mem, RAM_HI - RAM_LO, pages, &cnt, &gran);
        /* the diffs are written after the header: count first, so collect into a buffer in chunks */
        DWORD w;
        uint32_t nd = 0;
        uint8_t *op = outbuf + sizeof res;
        for (size_t pg = 0; pg < cnt; pg++) {
            uint32_t base = (uint32_t)(uintptr_t)pages[pg] - RAM_LO;
            for (uint32_t o = 0; o < gran; o++) {
                if (mem[base + o] != init[base + o]) {
                    if (nd < MAX_DIFF) { *(uint32_t *)op = base + o + RAM_LO; *(uint32_t *)(op + 4) = mem[base + o]; op += 8; } nd++;
                }
            }
            memcpy(mem + base, init + base, gran);
        }
        for (uint32_t o = 0; o < SPAD_N; o++) if (spad[o] != sinit[o]) { *(uint32_t *)op = SPAD_BASE + o; *(uint32_t *)(op + 4) = spad[o]; op += 8; nd++; }
        for (uint32_t o = 0; o < VUM_N; o++) if (vum[o] != vinit[o]) { *(uint32_t *)op = VUM_BASE + o; *(uint32_t *)(op + 4) = vum[o]; op += 8; nd++; }
        memcpy(spad, sinit, SPAD_N); memcpy(vum, vinit, VUM_N);
        res.ndiff = nd;
        memcpy(outbuf, &res, sizeof res);
        WriteFile(ho, outbuf, (DWORD)(op - outbuf), &w, 0);
        FlushFileBuffers(ho);
        /* the restore dirtied pages: reset the watch */
        cnt = 8300;
        GetWriteWatch(1, mem, RAM_HI - RAM_LO, pages, &cnt, &gran);
    }
    CloseHandle(ho);
    ExitProcess(0);
}
