/* GT4 port: two steps of the photo decoder (Photo Lab's slideshow), written from the PS2 code. The decomp has no C
 * for them; they were stubs, so no saved photo could be shown. */
typedef int s32;
typedef unsigned char u8;
#define AT(p, o) (*(s32 *)((char *)(p) + (o)))

s32 func_00470778(void *self, s32 comp) __asm__("_func_00470778"); /* one block's coefficients */
void photo_idct(char *self, s32 comp, s32 *out, s32 stride) __asm__("_func_004719F8");
s32 photo_component(char *self, s32 comp) __asm__("_func_0046FA10");

#define kRange ((const u8 *)0x006ACA50) /* a sample's 10 bits to 0..255 */
static s32 clamp(s32 v) { return kRange[(v + 16) >> 5 & 0x3FF]; }
static s32 scale(s32 v, s32 by) { return v * by >> 8; }

/* one line of the 8x8 inverse DCT (Arai, Agui and Nakajima's, 8 bits of fraction); v is worked in place */
static void idct_line(s32 v[8])
{
    const s32 sum04 = v[0] + v[4], dif04 = v[0] - v[4], sum26 = v[2] + v[6];
    const s32 mid = scale(v[2] - v[6], 362) - sum26;
    const s32 e0 = sum04 + sum26, e3 = sum04 - sum26, e1 = dif04 + mid, e2 = dif04 - mid;
    const s32 z13 = v[5] + v[3], z10 = v[5] - v[3], z11 = v[1] + v[7], z12 = v[1] - v[7];
    const s32 z5 = scale(z10 + z12, 473);
    const s32 o7 = z11 + z13;
    const s32 o6 = scale(z10, -669) + z5 - o7;
    const s32 o5 = scale(z11 - z13, 362) - o6;
    const s32 o4 = scale(z12, 277) - z5 + o5;
    v[0] = e0 + o7, v[7] = e0 - o7;
    v[1] = e1 + o6, v[6] = e1 - o6;
    v[2] = e2 + o5, v[5] = e2 - o5;
    v[4] = e3 + o4, v[3] = e3 - o4;
}

/* a component's block (+0x75C) times its table (+0x130, 264 bytes apart) to 8x8 samples; stride in samples */
void photo_idct(char *self, s32 comp, s32 *out, s32 stride)
{
    const s32 *coef = (const s32 *)(self + comp * 256 + 0x75C);
    const s32 *quant = (const s32 *)(self + comp * 264 + 0x130);
    s32 work[8][8], line[8], i, j;
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) line[j] = coef[j * 8 + i] * quant[j * 8 + i];
        idct_line(line);
        for (j = 0; j < 8; j++) work[j][i] = line[j];
    }
    for (j = 0; j < 8; j++, out += stride) {
        idct_line(work[j]);
        for (i = 0; i < 8; i++) out[i] = clamp(work[j][i]);
    }
}

/* a component's blocks of one unit: read, transformed and put into the unit's plane (+0xA68), each sample repeated
 * to the unit's full size unless the caller does that itself (+0x28). 1, or func_00470778's error */
s32 photo_component(char *self, s32 comp)
{
    const s32 h = AT(self, 8 + comp * 8), v = AT(self, 12 + comp * 8);
    s32 row, col, y, x, n, k;
    for (row = 0; row < v; row++) {
        for (col = 0; col < h; col++) {
            const s32 r = func_00470778(self, comp);
            if (r != 1) return r;
            AT(self, 0xA5C + comp * 4) = AT(self, 0x75C + comp * 256); /* the next block's DC is told from this one's */
            const s32 fullH = AT(self, 0x20), fullV = AT(self, 0x24), packed = AT(self, 0x28);
            s32 *plane = (s32 *)(unsigned long)(unsigned)(AT(self, 0xA68) + (fullH * fullV * comp << 8) + (row * h << 8) + col * 32);
            s32 *block = (s32 *)(self + comp * 256 + 0x45C);
            photo_idct(self, comp, packed ? plane : block, packed ? h * 8 : 8);
            if (packed) continue;
            const s32 wide = fullH / h, tall = fullV / v;
            for (y = 0; y < 8; y++, block += 8)
                for (n = 0; n < tall; n++, plane += (fullH - wide) * 8)
                    for (x = 0; x < 8; x++)
                        for (k = 0; k < wide; k++) *plane++ = block[x];
        }
    }
    return 1;
}
