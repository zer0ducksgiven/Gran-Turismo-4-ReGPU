// func_00563E10 (libmpeg): stores one IPU-decoded macroblock (384 s16 values, as BDEC wrote them to
// scratchpad) into the picture as 384 bytes, each clamped to 0..255. With `add` (a predicted
// macroblock) the values are residuals added to the bytes already there, the prediction.
// The EE code does this 16 values at a time with pmaxh/pminh/ppacb; it had no decomp source and
// linked as a stub, which left every movie frame empty.
#include <stdint.h>

static uint8_t Clamp(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

void movie_store_mb(uint8_t *dst, const int16_t *src, int add) __asm__("_func_00563E10");
void movie_store_mb(uint8_t *dst, const int16_t *src, int add)
{
    if (add)
        for (int i = 0; i < 384; i++)
            dst[i] = Clamp(src[i] + dst[i]);
    else
        for (int i = 0; i < 384; i++)
            dst[i] = Clamp(src[i]);
}
