#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace hal
{
// One cursor per DMA path. A packet can span transfers. IMAGE counts
// fragments, including the continuation at the start of a new transfer.
struct GifCursor
{
    bool inPacket = false;
    uint32_t flg = 0, nreg = 0, nloop = 0, loop = 0, reg = 0, skipQw = 0;
    uint64_t regs = 0;

    uint32_t Scan(const uint8_t* q, uint32_t qwc, uint64_t (&trx)[3], unsigned& seen)
    {
        uint32_t images = 0;
        while (qwc)
        {
            if (!inPacket)
            {
                uint64_t tag;
                memcpy(&tag, q, 8);
                memcpy(&regs, q + 8, 8);
                q += 16;
                qwc--;
                nloop = uint32_t(tag & 0x7FFF);
                flg = uint32_t(tag >> 58) & 3;
                nreg = uint32_t(tag >> 60);
                if (!nreg)
                    nreg = 16;
                loop = reg = 0;
                skipQw = flg == 1 ? (nloop * nreg + 1) / 2 : flg >= 2 ? nloop : 0;
                inPacket = nloop != 0;
                continue;
            }
            if (flg != 0)
            {
                const uint32_t n = std::min(skipQw, qwc);
                images += flg >= 2;
                q += size_t(n) * 16;
                qwc -= n;
                skipQw -= n;
                inPacket = skipQw != 0;
                continue;
            }
            if (((regs >> (4 * reg)) & 15) == 14)
            {
                const unsigned a = q[8];
                if (a >= 0x50 && a <= 0x52)
                {
                    memcpy(&trx[a - 0x50], q, 8);
                    seen |= 1u << (a - 0x50);
                }
            }
            q += 16;
            qwc--;
            if (++reg == nreg)
                reg = 0, loop++;
            inPacket = loop < nloop;
        }
        return images;
    }
};

// Only the UNPACK format, count and STCYCL affect the payload length.
// Address, mask, signedness and TOPS are still handled by Vu1Command.
struct UnpackPlan
{
    struct Entry { uint32_t key = 0, words = 0; };
    Entry entries[256]{};

    static uint32_t Words(uint32_t format, uint32_t count, uint32_t cl, uint32_t wl)
    {
        const uint32_t vn = format >> 2, vl = format & 3, n = count ? count : 256;
        if (!wl)
            wl = 1;
        const uint32_t data = wl <= cl ? n : (n / wl) * cl + std::min(n % wl, cl);
        const uint32_t bits = format == 15 ? 16 : (32u >> vl) * (vn + 1);
        return (data * bits + 31) / 32;
    }

    uint32_t Lookup(uint32_t format, uint32_t count, uint32_t cl, uint32_t wl)
    {
        const uint32_t key = 0x80000000u | (format << 24) | (count << 16) | (cl << 8) | wl;
        Entry& e = entries[(key * 0x9E3779B9u) >> 24];
        if (e.key != key)
            e = {key, Words(format, count, cl, wl)};
        return e.words;
    }
};
}
