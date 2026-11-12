// func_00565EF8 (libstream): looks up the channel for `source` in the table, drains its ring so the
// newest record is in a local buffer, and returns it as {x, y, w, h}: three little-endian u16s, and h
// built by OR-ing 2*k for every nonzero byte 6+k. All zero if the table is inactive or lookup fails.
#include <stdint.h>

typedef struct Rect16 {
    int16_t x, y, w, h;
} Rect16;

int func_005657E0(void *o, int i, int *out);
int func_00554DD8(void *ring, char *buffer, int capacity);

Rect16 stream_get_rect(char *table, int source) __asm__("_func_00565EF8");
Rect16 stream_get_rect(char *table, int source)
{
    Rect16 r = {0, 0, 0, 0};
    uint8_t buf[0x20];
    int idx;
    int32_t *ent;

    if (*(int32_t *)(table + 0x14) == 0)
        return r;
    if (func_005657E0(*(void **)(table + 0x60), source, &idx) != 0)
        return r;
    ent = (int32_t *)(table + idx * 36 + 0x6C);
    // Read until the ring is empty; a zero-length read leaves the last record in buf.
    while (func_00554DD8(*(void **)(table + 8 + idx * 4), (char *)buf, ent[1]) != 0)
        ;
    r.x = (int16_t)(buf[0] | buf[1] << 8);
    r.y = (int16_t)(buf[2] | buf[3] << 8);
    r.w = (int16_t)(buf[4] | buf[5] << 8);
    for (int i = 6, v = 0; i < ent[1]; i++, v += 2)
        if (buf[i])
            r.h = (int16_t)(r.h | v);
    return r;
}
