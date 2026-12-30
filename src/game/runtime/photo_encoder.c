/* GT4 port: the photo encoder's setup, written from the PS2 code. The decomp has no C for it and
 * tools/gen_recomp.py can't take its MMI multiplies, so it was a stub that answered "failed": every
 * photo saved to the card was empty.
 * Takes the components' sampling (2x2, 1x1, 1x1 for 4:2:0) and the quality (1..100): one buffer per
 * component, the JPEG quantisation tables scaled to the quality, and their DCT divisors. */
typedef int s32;
typedef struct { s32 h, v; } Sampling;
typedef struct {
    s32 error, detail, ready;
    Sampling comp[3];
    s32 maxH, minH, maxV, minV;     /* 0x24 */
    s32 cosine[64];                 /* 0x34 */
    s32 quant[3][64];               /* 0x134 */
    s32 divisor[3][64];             /* 0x434 */
    s32 block[3];                   /* 0x734: game addresses */
    s32 coef[64];                   /* 0x740 */
    s32 previous[3];                /* 0x840 */
} Encoder;
/* the tables for luminance and chrominance */
#define kLuma ((const s32 *)0x006ABAB8)
#define kChroma ((const s32 *)0x006ABBB8)
s32 func_00470D60(void *) __asm__("_func_00470D60");
s32 func_00471F10(void *) __asm__("_func_00471F10");
s32 func_00471F30(void *) __asm__("_func_00471F30");
s32 func_00471F50(void *) __asm__("_func_00471F50");
s32 func_00471F70(void *) __asm__("_func_00471F70");
s32 func_00471F90(void *) __asm__("_func_00471F90");
s32 func_00575DC8(s32) __asm__("_func_00575DC8"); /* malloc */
s32 photo_encoder_setup(Encoder *self, Sampling *sampling, s32 quality) __asm__("_func_00470DF0");

s32 photo_encoder_setup(Encoder *self, Sampling *sampling, s32 quality)
{
    s32 i, c, row, col;
    func_00470D60(self);
    for (i = 2; i >= 0; i--) self->previous[i] = 0;
    if (func_00471F90(sampling) == 0) {
        self->detail = 1;
        self->error = 1;
        return 0;
    }
    for (i = 0; i < 3; i++) self->comp[i] = sampling[i];
    self->maxH = func_00471F10(sampling);
    self->minH = func_00471F30(sampling);
    self->maxV = func_00471F50(sampling);
    self->minV = func_00471F70(sampling);
    for (i = 0; i < 3; i++) {
        self->block[i] = func_00575DC8((self->comp[i].h * self->comp[i].v) << 8);
        if (self->block[i] == 0) {
            self->error = 2;
            self->detail = 1;
            return 0;
        }
    }
    s32 scale, over;
    if (quality < 50) {
        scale = 50;
        over = quality > 0 ? quality : 1;
    } else {
        scale = quality > 100 ? 0 : 100 - quality;
        over = 50;
    }
    for (i = 0; i < 64; i++) {
        self->quant[0][i] = kLuma[i] * scale / over;
        self->quant[1][i] = self->quant[2][i] = kChroma[i] * scale / over;
    }
    for (c = 0; c < 3; c++) {
        for (i = 0; i < 64; i++) {
            s32 q = self->quant[c][i];
            if (q <= 0) q = 1;
            if (q >= 256) q = 255;
            self->quant[c][i] = q;
        }
        for (row = 0; row < 8; row++) {
            const s32 f = row == 0 ? 0x5A82 : 0x8000; /* 1/sqrt(2) and 1, in 15 bits */
            for (col = 0; col < 8; col++)
                self->divisor[c][row * 8 + col] =
                    (col == 0 ? (f >> 15) * 0x5A82 + ((f & 0x7FFF) * 0x5A82 >> 15) : f) / self->quant[c][row * 8 + col];
        }
    }
    self->detail = 0;
    self->ready = 1;
    return 1;
}
