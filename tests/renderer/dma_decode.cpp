#include "hal/arch_opt.h"
#include "hal/dma_decode.h"
#include <cassert>
#include <vector>

int main()
{
    using namespace hal;
    static_assert(arch::ForCores(0).watchUs == 200);
    static_assert(arch::ForCores(2).inlineVu && !arch::ForCores(4).inlineVu);
    static_assert(arch::ForCores(4).spins < arch::ForCores(8).spins);

    // Empty tag, odd REGLIST, PACKED A+D with NREG=0, both IMAGE modes.
    struct Q { uint64_t lo, hi; };
    std::vector<Q> stream{{0, 0}, {1ull << 58 | 3ull << 60 | 1, 0}, {}, {},
                          {1, 0xEEEEEEEEEEEEEEEEull}};
    for (unsigned i = 0; i < 16; ++i)
        stream.push_back({100 + i, 0x50 + i});
    stream.push_back({2ull << 58 | 3, 0});
    stream.insert(stream.end(), 3, Q{});
    stream.push_back({3ull << 58 | 1, 0});
    stream.push_back({});
    for (size_t split = 0; split <= stream.size(); ++split)
    {
        GifCursor cursor;
        uint64_t regs[3]{};
        unsigned seen = 0;
        const auto* p = reinterpret_cast<const uint8_t*>(stream.data());
        unsigned images = cursor.Scan(p, uint32_t(split), regs, seen);
        images += cursor.Scan(p + split * 16, uint32_t(stream.size() - split), regs, seen);
        assert(!cursor.inPacket && seen == 7 && regs[0] == 100 && regs[1] == 101 && regs[2] == 102);
        assert(images == (split == 23 || split == 24 ? 3u : 2u));
    }
    UnpackPlan plan;
    for (unsigned cl : {0, 1, 3, 255})
        for (unsigned wl : {0, 1, 5, 255})
            for (unsigned format = 0; format < 16; ++format)
                for (unsigned n = 0; n < 256; ++n)
                {
                    unsigned elements = 0;
                    for (unsigned i = 0; i < (n ? n : 256); ++i)
                        elements += i % (wl ? wl : 1) < cl;
                    const unsigned bits = format == 15 ? 16 : (format / 4 + 1) * (32 >> (format % 4));
                    for (int repeat = 0; repeat < 2; ++repeat)
                        assert(plan.Lookup(format, n, cl, wl) == (elements * bits + 31) / 32);
                }
}
