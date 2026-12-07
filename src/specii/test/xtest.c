/* xtest.c: harness of tools/specii_xtest.py.  Runs the translated Spec II functions on the cases the
 * script generated and writes the final state, for comparison with the script's reference interpreter.
 * Built for x86-64 Windows without a CRT (guest memory needs the low 32 MB of the address space, which a
 * 64-bit process has free):  xtest.exe image.bin cases.bin results.bin
 *
 * Guest memory: 0x20000..0x2000000 holds the image; a case fills 64 KB at 0x1F00000 from xorshift32(seed). */
#include "../ee_ctx.h"

typedef void *HANDLE;
typedef unsigned long DWORD;
#define DLL __declspec(dllimport)
DLL void *VirtualAlloc(void *, size_t, DWORD, DWORD);
DLL DWORD GetWriteWatch(DWORD, void *, size_t, void **, size_t *, DWORD *);
DLL DWORD ResetWriteWatch(void *, size_t);
DLL HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DLL int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
DLL int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DLL DWORD GetFileSize(HANDLE, DWORD *);
DLL int CloseHandle(HANDLE);
DLL void ExitProcess(unsigned);
DLL DWORD GetLastError(void);
DLL size_t VirtualQuery(const void *, void *, size_t);
DLL const char *GetCommandLineA(void);
DLL void *AddVectoredExceptionHandler(unsigned long, void *);
DLL HANDLE CreateThread(void *, size_t, DWORD (*)(void *), void *, DWORD, DWORD *);
DLL HANDLE GetCurrentThread(void);
DLL HANDLE OpenThread(DWORD, int, DWORD);
DLL DWORD GetCurrentThreadId(void);
DLL DWORD SuspendThread(HANDLE);
DLL DWORD ResumeThread(HANDLE);
DLL int GetThreadContext(HANDLE, void *);
DLL int SetThreadContext(HANDLE, const void *);
DLL void Sleep(DWORD);
DLL HANDLE GetStdHandle(DWORD);
DLL void *GetModuleHandleA(const char *);
DLL DWORD GetTickCount(void);

#pragma clang optimize off
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int v, size_t n) { char *a = d; while (n--) *a++ = (char)v; return d; }
void *memmove(void *d, const void *s, size_t n) { char *a = d; const char *b = s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } return d; }
int _fltused;
int memcmp(const void *x, const void *y, size_t n) { const unsigned char *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
#pragma clang optimize on

#define MEM_BASE 0x20000u
#define MEM_END 0x2000000u
#define SCRATCH 0x1F00000u
#define SCRATCH_N 0x10000u
#define MAX_DIFF 4096

#pragma pack(push, 1)
typedef struct { uint32_t addr, seed; uint64_t gpr[32], up[32]; uint32_t f[32]; uint64_t hi, lo; } Case;
typedef struct { uint32_t status, ndiff; uint64_t gpr[32]; uint64_t hl[4]; uint32_t f[32]; uint32_t facc, fpcond, pad0, pad1; uint64_t up[32]; } ResHead;
#pragma pack(pop)

static int g_trace;
static void *jb[5];
static volatile uint32_t g_status;   /* 0 ok, 1 access violation, 2 hook (syscall/unhandled/...), 3 call miss, 4 timeout */
static volatile DWORD g_start;      /* tick count when the running case began, 0 = idle */
static EeCtx ctx;
static void dbg(const char *m) { DWORD w; int n = 0; while (m[n]) n++; if (g_trace) WriteFile(GetStdHandle((DWORD)-12), m, n, &w, 0); }
static void dbgx(uint64_t v) { char b[18]; for (int d = 15; d >= 0; d--) b[15 - d] = "0123456789abcdef"[(v >> (d * 4)) & 15]; b[16] = '\n'; b[17] = 0; dbg(b); }
/* The setjmp frame lives in its own function: after a longjmp the caller's register variables are garbage. */
__attribute__((noinline)) static uint32_t run_guarded(uint32_t addr)
{
    g_status = 0;
    if (ctx.gpr[0].d[0] || ctx.gpr[0].d[1]) dbg("R0 BAD at start\n");
    if (!__builtin_setjmp(jb)) { g_start = GetTickCount() | 1; gt4s_call(&ctx, addr); }
    g_start = 0;
    if (ctx.gpr[0].d[0] || ctx.gpr[0].d[1]) dbg("R0 BAD at end\n");
    return g_status;
}

static void bail(uint32_t s) { g_status = s; __builtin_longjmp(jb, 1); }
void gt4s_call_miss(EeCtx *c, uint32_t t) { (void)c; (void)t; bail(3); }
void gt4s_bad_jump(EeCtx *c, uint32_t pc, uint32_t t) { (void)c; (void)pc; (void)t; bail(3); }
void gt4s_syscall(EeCtx *c, uint32_t code) { (void)c; (void)code; bail(2); }
void gt4s_trap(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)pc; (void)w; bail(2); }
void gt4s_unhandled(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)pc; (void)w; bail(2); }
uint32_t gt4s_mfc0(EeCtx *c, uint32_t r) { (void)c; (void)r; bail(2); return 0; }
void gt4s_mtc0(EeCtx *c, uint32_t r, uint32_t v) { (void)c; (void)r; (void)v; bail(2); }
void gt4s_cop0(EeCtx *c, uint32_t pc, uint32_t w) { (void)c; (void)pc; (void)w; bail(2); }
void gt4s_vcallms(EeCtx *c, uint32_t a) { (void)c; (void)a; bail(2); }
/* what rt/interp.c (linked in: the translations' E_DIRTY prologues call it) needs */
void gt4_dbg(const char *fmt, ...) { (void)fmt; }
void gt4s_fatal(const char *what, uint32_t a, uint32_t b) { (void)what; (void)a; (void)b; bail(2); }
int gt4s_rt_callback(EeCtx *c, uint32_t t) { (void)c; (void)t; return 0; }
void gt4s_spin(EeCtx *c) { (void)c; }
void gt4s_io_store(EeCtx *c, uint32_t a) { (void)c; (void)a; }
void **gt4s_sj_buf(uint32_t b) { static void *buf[5]; (void)b; return buf; }
extern void gt4s_code_put(uint32_t addr, const void *src, uint32_t bytes);
static int g_interp;   /* argument 'i': every function is marked dirty, so the cases run in rt/interp.c */

/* Watchdog: a case that loops forever is redirected to bail(4) by moving the main thread's Rip. */
static DWORD g_main_tid;
static void timeout_stub(void) { bail(4); }
static DWORD watchdog(void *arg)
{
    (void)arg;
    static char buf[1300] __attribute__((aligned(16)));
    HANDLE th = OpenThread(0x1A, 0, g_main_tid);   /* suspend/resume | get/set context */
    { DWORD w3; WriteFile(GetStdHandle((DWORD)-12), th ? "wthr\n" : "wnul\n", 5, &w3, 0); }
    for (;;) {
        Sleep(100);
        DWORD s = g_start;
        if (s && GetTickCount() - s > 2000) {
            { DWORD w3; WriteFile(GetStdHandle((DWORD)-12), "wd" "\n", 3, &w3, 0); }
            SuspendThread(th);
            *(DWORD *)(buf + 0x30) = 0x100001;     /* CONTEXT_CONTROL */
            GetThreadContext(th, buf);
            *(uint64_t *)(buf + 0xF8) = (uint64_t)(uintptr_t)timeout_stub;
            *(uint64_t *)(buf + 0x98) = ((*(uint64_t *)(buf + 0x98) - 256) & ~15ull) - 8;
            SetThreadContext(th, buf);
            g_start = 0;
            ResumeThread(th);
        }
    }
    return 0;
}

typedef struct { DWORD code; DWORD flags; void *rec; void *addr; DWORD np, pad; uint64_t info[4]; } ExcRec;
typedef struct { ExcRec *rec; void *ctxrec; } ExcPtrs;
static long veh(ExcPtrs *p)
{
    if (p->rec->code == 0xC0000005u) {   /* access violation */
        if (g_trace) {
            char b[40]; uint64_t v[2] = { (uint64_t)(uintptr_t)p->rec->addr - (uint64_t)(uintptr_t)GetModuleHandleA(0), p->rec->info[1] };
            DWORD w; int n = 0;
            for (int k = 0; k < 2; k++) { for (int d = 15; d >= 0; d--) b[n++] = "0123456789abcdef"[(v[k] >> (d * 4)) & 15]; b[n++] = k ? '\n' : ' '; }
            WriteFile(GetStdHandle((DWORD)-12), b, n, &w, 0);
        }
        bail(1);
    }
    return 0;
}

static uint32_t rng;
static uint32_t xs(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static const char *arg(const char *p, char *out)
{
    while (*p == ' ') p++;
    if (*p == '"') { p++; while (*p && *p != '"') *out++ = *p++; if (*p) p++; }
    else while (*p && *p != ' ') *out++ = *p++;
    *out = 0;
    return p;
}

static void *readfile(const char *name, DWORD *size)
{
    HANDLE h = CreateFileA(name, 0x80000000u, 1, 0, 3, 0x80, 0);
    if (h == (HANDLE)-1) ExitProcess(10);
    *size = GetFileSize(h, 0);
    void *buf = VirtualAlloc(0, *size, 0x3000, 4);
    DWORD got = 0;
    if (!ReadFile(h, buf, *size, &got, 0) || got != *size) ExitProcess(11);
    CloseHandle(h);
    return buf;
}

void xtest_main(void)
{
    char p1[260], p2[260], p3[260];
    const char *cl = GetCommandLineA();
    char skip[260];
    cl = arg(cl, skip); cl = arg(cl, p1); cl = arg(cl, p2); cl = arg(cl, p3); { char t[8]; arg(cl, t); for (int q = 0; t[q]; q++) { g_trace |= t[q] == 't'; g_interp |= t[q] == 'i'; } }
    DWORD isz, csz;
    /* guest memory at its own addresses, with write watch; first, before anything else takes low addresses */
    uint8_t *mem = VirtualAlloc((void *)(uintptr_t)MEM_BASE, MEM_END - MEM_BASE, 0x3000 | 0x200000, 4);
    if (mem != (uint8_t *)(uintptr_t)MEM_BASE) {
        struct { void *b, *ab; DWORD ap; DWORD pad; size_t sz; DWORD st, pr, ty, pad2; } mi;
        mi.sz = 0;
        for (uintptr_t a = MEM_BASE; a < MEM_END; a += mi.sz) {
            VirtualQuery((void *)a, &mi, sizeof mi);
            if (mi.st != 0x10000) ExitProcess((DWORD)(a >> 12) * 100000 + (DWORD)(mi.sz >> 12) * 100 + (mi.st >> 12));
        }
        ExitProcess(GetLastError() + 1000);
    }
    uint8_t *image = readfile(p1, &isz);
    uint8_t *cases = readfile(p2, &csz);
    uint8_t *init = VirtualAlloc(0, MEM_END - MEM_BASE, 0x3000, 4);
    memcpy(init, image + MEM_BASE, MEM_END - MEM_BASE);
    memcpy(mem, init, MEM_END - MEM_BASE);
    if (g_interp) {
        gt4s_code_put(0x100000u, (const void *)(uintptr_t)0x100000u, 0x500000u);
        for (uint32_t f = 0; f < gt4s_fnrange_count; f++)
            gt4s_dirty[f] = 1;
    }
    AddVectoredExceptionHandler(1, (void *)veh);
    g_main_tid = GetCurrentThreadId();
    CreateThread(0, 0, watchdog, 0, 0, 0);
    uint32_t n = *(uint32_t *)cases;
    const Case *cs = (const Case *)(cases + 4);
    size_t cap = (size_t)n * (sizeof(ResHead) + 8 * MAX_DIFF) / 8;
    uint8_t *out = VirtualAlloc(0, cap, 0x3000, 4);
    size_t outn = 0;
    static void *pages[8300];
    for (uint32_t i = 0; i < n; i++) {
        const Case *k = &cs[i];
        rng = k->seed ? k->seed : 1;
        for (uint32_t o = 0; o < SCRATCH_N; o += 4) {
            uint32_t v = xs();
            *(uint32_t *)(init + SCRATCH - MEM_BASE + o) = v;
            *(uint32_t *)(uintptr_t)(SCRATCH + o) = v;
        }
        size_t cnt = 8300; DWORD gran;
        GetWriteWatch(1, mem, MEM_END - MEM_BASE, pages, &cnt, &gran);   /* reset */
        memset(&ctx, 0, sizeof ctx);
        for (int r = 0; r < 32; r++) { ctx.gpr[r].d[0] = k->gpr[r]; ctx.gpr[r].d[1] = k->up[r]; }
        ctx.gpr[0].d[0] = 0; ctx.gpr[0].d[1] = 0;
        for (int r = 0; r < 32; r++) ctx.f[r] = k->f[r];
        ctx.hi = k->hi; ctx.lo = k->lo;
        if (ctx.gpr[0].d[0]) dbg("R0 BAD after init\n");
        g_status = 0;
        if (ctx.gpr[0].d[0]) dbg("R0 BAD after status\n");
        if (g_trace) {
            char line[40]; int n2 = 0; uint32_t v = i;
            for (int d = 7; d >= 0; d--) line[n2++] = "0123456789abcdef"[(k->addr >> (d * 4)) & 15];
            line[n2++] = ' ';
            char tmp[12]; int t = 0; do { tmp[t++] = '0' + v % 10; v /= 10; } while (v);
            while (t) line[n2++] = tmp[--t];
            line[n2++] = '\n';
            if (ctx.gpr[0].d[0]) dbg("R0 BAD before write\n");
            DWORD w2; WriteFile(GetStdHandle((DWORD)-12), line, n2, &w2, 0);
        }
        if (ctx.gpr[0].d[0]) { dbg("R0 BAD before run\n"); dbgx(ctx.gpr[0].d[0]); dbgx(ctx.gpr[0].d[1]); dbgx((uint64_t)(uintptr_t)&ctx); dbgx((uint64_t)(uintptr_t)jb); }
        uint32_t st = run_guarded(k->addr);
        ResHead *h = (ResHead *)(out + outn);
        memset(h, 0, sizeof *h);
        h->status = st;
        for (int r = 0; r < 32; r++) { h->gpr[r] = ctx.gpr[r].d[0]; h->up[r] = ctx.gpr[r].d[1]; h->f[r] = ctx.f[r]; }
        h->hl[0] = ctx.hi; h->hl[1] = ctx.lo; h->hl[2] = ctx.hi1; h->hl[3] = ctx.lo1;
        h->facc = ctx.facc; h->fpcond = ctx.fpcond;
        outn += sizeof *h;
        cnt = 8300;
        GetWriteWatch(1, mem, MEM_END - MEM_BASE, pages, &cnt, &gran);
        dbg("B\n");
        uint32_t nd = 0;
        for (size_t pg = 0; pg < cnt; pg++) {
            uint32_t base = (uint32_t)(uintptr_t)pages[pg] - MEM_BASE;
            for (uint32_t o = 0; o < gran; o++) {
                if (mem[base + o] != init[base + o]) {
                    if (nd < MAX_DIFF) {
                        *(uint32_t *)(out + outn) = base + o + MEM_BASE;
                        *(uint32_t *)(out + outn + 4) = mem[base + o];
                        outn += 8;
                    }
                    nd++;
                }
            }
            memcpy(mem + base, init + base, gran);
        }
        dbg("C\n");
        h->ndiff = nd < MAX_DIFF ? nd : MAX_DIFF;
        GetWriteWatch(1, mem, MEM_END - MEM_BASE, pages, &cnt, &gran);   /* the restore dirtied pages: reset */
    }
    HANDLE ho = CreateFileA(p3, 0x40000000u, 0, 0, 2, 0x80, 0);
    DWORD wr;
    if (ho == (HANDLE)-1 || !WriteFile(ho, out, (DWORD)outn, &wr, 0)) ExitProcess(13);
    CloseHandle(ho);
    ExitProcess(0);
}
