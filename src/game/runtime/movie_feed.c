// func_0054F420 (libstream): the movie stream feeder, which had no decomp source and linked as a stub.
// It requests a read of `size` bytes into `buf` from the stream object at 0x0086F640, waits for it,
// and then rewrites each 0x1400-byte sector in place as one MPEG video PES packet. A sector holds
// records {u32 len; u32 skip; u32 pesLen; u32 pad} followed by `len` bytes of video data at offset
// `skip` (padded to 16 bytes). The packet is the header 00 00 01 E0 <pesLen, big-endian> followed by
// the records' data, packed together. A sector that fails the checks becomes the stop code
// 00 00 01 B9 00 00.
#include <stdint.h>

void func_00578500(int sema);
void func_00576AD8(void *p, int size);
int func_00578168(void *obj, int a1, int a2, void *buf, int size);
void func_0054F2C0(void *dst, const void *src, int size);

static void Stop(uint8_t *p)
{
    p[0] = 0;
    p[1] = 0;
    p[2] = 1;
    p[3] = 0xB9;
    p[4] = 0;
    p[5] = 0;
}

void movie_feed(uint8_t *buf, int size) __asm__("_func_0054F420");
void movie_feed(uint8_t *buf, int size)
{
    uint8_t *g = (uint8_t *)(uintptr_t)0x0086F640;
    for (int i = 0; i < 16; i++)
        buf[i] = 0;
    func_00578500(*(int *)g);
    *(uint8_t **)(g + 0x40) = buf;
    *(int *)(g + 0x44) = size;
    func_00576AD8(buf, size);
    func_00578168(g, 2, 0, 0, 0);

    for (uint8_t *sector = buf; size > 0; sector += 0x1400, size -= 0x1400)
    {
        uint8_t *rec = sector;
        uint32_t len = ((uint32_t *)rec)[0], skip = ((uint32_t *)rec)[1], pes = ((uint32_t *)rec)[2];
        if (skip >= 4 || len == 0 || len >= 0x13F0 || pes == 0 || pes > 0xFFFF)
        {
            Stop(sector);
            continue;
        }
        uint8_t *out = sector;
        out[0] = 0;
        out[1] = 0;
        out[2] = 1;
        out[3] = 0xE0;
        out[4] = (uint8_t)(pes >> 8);
        out[5] = (uint8_t)pes;
        out += 6;
        uint32_t room = 0x13F0;
        for (;;)
        {
            if (len == 0)
                break;
            func_0054F2C0(out, rec + 0x10 + skip, (int)len);
            out += len;
            const uint32_t step = (skip + len + 15) & ~15u;
            rec += 0x10 + step;
            room = room - step - 0x10;
            skip = ((uint32_t *)rec)[1];
            len = ((uint32_t *)rec)[0];
            if (skip >= 4 || len >= room)
                break;
        }
    }
}
