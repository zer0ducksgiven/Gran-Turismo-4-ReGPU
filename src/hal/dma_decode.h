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
    struct Run { Entry steps[8]{}; };
    Run runs[128]{};

    static uint32_t Words(uint32_t format, uint32_t count, uint32_t cl, uint32_t wl)
    {
        const uint32_t vn = format >> 2, vl = format & 3, n = count ? count : 256;
        if (!wl)
            wl = 1;
        const uint32_t data = wl <= cl ? n : (n / wl) * cl + std::min(n % wl, cl);
        const uint32_t bits = format == 15 ? 16 : (32u >> vl) * (vn + 1);
        return (data * bits + 31) / 32;
    }

    // A hit skips the generic VIF command dispatch. Read the next code
    // only after issuing the preceding one. Any IRQ, partial payload or
    // command that can change STCYCL goes through the normal parser.
    template<class Issue>
    uint32_t Execute(const uint32_t* w, uint32_t count, uint32_t cycle, Issue issue)
    {
        if (!count || (w[0] >> 29) != 3)
            return 0;
        Run& run = runs[((w[0] ^ cycle) * 0x9E3779B9u) >> 25];
        uint32_t i = 0;
        for (Entry& e : run.steps)
        {
            if (i == count || (w[i] >> 29) != 3) // 0x60..0x7f, no interrupt bit
                break;
            const uint32_t code = w[i];
            const uint32_t key = (code & 0x7FFF0000u) | cycle;
            if (e.key != key)
                e = {key, Words((code >> 24) & 15, (code >> 16) & 255, cycle & 255, cycle >> 8)};
            if (!e.words || e.words > count - i - 1)
                break;
            issue(code, w + i + 1, e.words);
            i += 1 + e.words;
        }
        return i;
    }
};
}
