/* The Spec II hook's code-writing helpers (src/specii/host_overrides.txt). On the PS2 the hook patches
 * game code in RAM at start-up and when a setting toggles. Here code is translated ahead of time: the
 * start-up patches are applied to the image before translation (tools/specii_image.py), and the code
 * range is not mapped. A write into code is recorded (gt4s_code_word) for the run-time patch sites;
 * a write into data happens as on the PS2. */
#include "../ee_ctx.h"

extern void gt4_dbg(const char *fmt, ...);

#define CODE_END 0x00600000u /* hal::kRamFirst: below it nothing is mapped */
#define SITES 256

static uint32_t g_site[SITES], g_word[SITES];
static int g_sites;

/* The word the hook last wrote at a code address, or `dflt` (the image's word) if it never did. */
uint32_t gt4s_code_word(uint32_t addr, uint32_t dflt)
{
    for (int i = 0; i < g_sites; i++)
        if (g_site[i] == addr)
            return g_word[i];
    return dflt;
}

static void code_write(uint32_t addr, uint32_t word, uint32_t mask)
{
    int i = 0;
    while (i < g_sites && g_site[i] != (addr & ~3u))
        i++;
    if (i == g_sites) {
        if (g_sites == SITES)
            return;
        g_site[g_sites] = addr & ~3u;
        g_word[g_sites++] = 0; /* (a partial write over an unknown word: only the written bytes count) */
    }
    const uint32_t shift = (addr & 3u) * 8u;
    g_word[i] = (g_word[i] & ~(mask << shift)) | ((word & mask) << shift);
}

static int is_code(uint32_t a) { return (a & 0x1FFFFFFFu) < CODE_END; }

static void put32(EeCtx *c, uint32_t a, uint32_t w)
{
    (void)c;
    if (is_code(a))
        code_write(a, w, 0xFFFFFFFFu);
    else
        *(volatile uint32_t *)E_PTR(a) = w;
}

void f_0068A794(EeCtx *c) { put32(c, G32(4), 0x0C000000u | ((G32(5) >> 2) & 0x03FFFFFFu)); } /* jal a1 */
void f_0068A84C(EeCtx *c) { put32(c, G32(4), 0x08000000u | ((G32(5) >> 2) & 0x03FFFFFFu)); } /* j a1 */
void f_0068A7E4(EeCtx *c) { put32(c, G32(4), G32(5)); }
void f_0068A918(EeCtx *c) { put32(c, G32(4), G32(5)); }
void f_0068A814(EeCtx *c) { put32(c, G32(4), c->f[13]); }
void f_0068A8DC(EeCtx *c)
{
    const uint32_t a = G32(4);
    if (is_code(a))
        code_write(a, G32(5), 0xFFFFu);
    else
        *(volatile uint16_t *)E_PTR(a) = (uint16_t)G32(5);
}
