#pragma once
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hal
{
// Only for PSMCT32 with a fully covered source rectangle. Leave partial
// transfers to the pixel loop and return the end of the copied rows so
// the caller can pad after releasing the snapshot lock.
inline uint8_t* CopyReadbackRows(uint8_t* dst, uint32_t qwc, const uint32_t* src,
                                 uint32_t stride, uint32_t w, uint32_t h)
{
    if (!w || !h || size_t(w) * h > size_t(qwc) * 4)
        return nullptr;
    for (uint32_t y = 0; y < h; ++y)
    {
        memcpy(dst, src + size_t(y) * stride, size_t(w) * 4);
        dst += size_t(w) * 4;
    }
    return dst;
}

// SyncReadback needs to know if a target was drawn anywhere in this
// frame. Index the append-only prefix on demand, after PageIntoBuffer
// and local copies have established their final destinations.
class FrameWrites
{
    std::bitset<512> destinations;
    size_t indexed = 0;

public:
    template<class Prims>
    bool Contains(const Prims& prims, uint32_t bp)
    {
        if (bp & 31 || bp >= 16384)
            return false;
        const uint32_t page = bp / 32;
        while (!destinations[page] && indexed < prims.size())
            destinations.set(prims[indexed++].frame & 511);
        return destinations[page];
    }
    void Reset()
    {
        if (indexed)
            destinations.reset();
        indexed = 0;
    }
};
}
