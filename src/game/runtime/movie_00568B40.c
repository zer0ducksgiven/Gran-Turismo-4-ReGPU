// func_00568B40 (libmpeg): forms the 16x16 luma prediction (stride 16) from the reference window built
// by func_00569938 (stride 32), with half-pel interpolation in x/y; with `avg` set it averages the
// result into the prediction already in dst (the second direction of a bidirectional block).
#include <stdint.h>

void movie_pred_luma(uint8_t *dst, const uint8_t *win, int x, int y, int mvx, int mvy, int avg) __asm__("_func_00568B40");
void movie_pred_luma(uint8_t *dst, const uint8_t *win, int x, int y, int mvx, int mvy, int avg)
{
    const uint8_t *s = win + ((y + (mvy >> 1)) & 15) * 32 + ((x + (mvx >> 1)) & 15);
    int hx = mvx & 1, hy = mvy & 1;

    for (int r = 0; r < 16; r++, s += 32, dst += 16)
        for (int i = 0; i < 16; i++) {
            int p;
            if (hx && hy)
                p = (s[i] + s[i + 1] + s[i + 32] + s[i + 33] + 2) >> 2;
            else if (hx)
                p = (s[i] + s[i + 1] + 1) >> 1;
            else if (hy)
                p = (s[i] + s[i + 32] + 1) >> 1;
            else
                p = s[i];
            // The EE adds pcgth(sum, -1) >> 15, which is always 1 for these non-negative sums.
            dst[i] = (uint8_t)(avg ? (p + dst[i] + 1) >> 1 : p);
        }
}
