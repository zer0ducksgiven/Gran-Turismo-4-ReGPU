#pragma once
// The still pictures the menus show behind a page until its film is there, or for as long as there is none
// (mpeg/main/course.ipic: Arcade's courses): "ipua", how many, { where, name[28] } each; then the pictures:
// "ipum", its bytes less 8, width and height, the PS2's IPU data. Every number is little-endian.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hal
{
class Stills
{
public:
    static constexpr uint32_t kMost = 256; // pictures in an archive: more isn't one

    // archive: the whole of it, or as the game holds it (its size not known: what its own numbers say is trusted)
    explicit Stills(const uint8_t* archive) : d(archive)
    {
        if (!d || memcmp(d, "ipua", 4) || !U32(4) || U32(4) > kMost)
            return;
        count = U32(4), first = ~0u;
        for (uint32_t i = 0; i < count; i++)
        {
            const uint32_t at = U32(kHead + i * kEntry);
            first = std::min(first, at), end = std::max(end, at);
        }
        if (first < kHead + count * kEntry || end > (64u << 20) || memcmp(d + end, "ipum", 4))
            count = 0;
        else
            end = Aligned(end + U32(end + 4) + 8);
    }
    bool good() const { return count != 0; }
    // the place of a picture in it, and its bytes; nothing when there is no such one
    std::optional<std::pair<uint32_t, uint32_t>> Find(const char* name) const
    {
        for (uint32_t i = 0; i < count; i++)
            if (const uint32_t at = U32(kHead + i * kEntry); !strncmp(reinterpret_cast<const char*>(d + kHead + i * kEntry + 4), name, kEntry - 4))
                return memcmp(d + at, "ipum", 4) ? std::nullopt : std::optional(std::pair{ at, U32(at + 4) + 8 });
        return std::nullopt;
    }
    // The size of this archive with one more picture of that many bytes, or 0 when its list has no room for one more
    uint32_t With(uint32_t bytes) const { return good() && first >= kHead + (count + 1) * kEntry ? end + Aligned(bytes) : 0; }
    // It with that picture, into to (With() bytes)
    void Add(uint8_t* to, const char* name, const uint8_t* picture, uint32_t bytes) const
    {
        memcpy(to, d, end), memset(to + end, 0, Aligned(bytes)), memcpy(to + end, picture, bytes);
        uint8_t* const entry = to + kHead + count * kEntry;
        const uint32_t now = count + 1;
        memcpy(to + 4, &now, 4), memcpy(entry, &end, 4);
        memset(entry + 4, 0, kEntry - 4), memcpy(entry + 4, name, std::min<size_t>(strlen(name), kEntry - 5));
    }

private:
    static constexpr uint32_t kHead = 8, kEntry = 32;
    static uint32_t Aligned(uint32_t n) { return (n + 63) & ~63u; }
    uint32_t U32(size_t at) const { uint32_t v; memcpy(&v, d + at, 4); return v; }
    const uint8_t* d;
    uint32_t count = 0, first = 0, end = 0;
};
}
