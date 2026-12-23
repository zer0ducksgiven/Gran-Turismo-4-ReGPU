#pragma once
// GT4's model files (MDLS, "Tex1" pictures inside) as bytes to be changed: numbers in them, and the list at their end of the
// places that hold addresses, which the game moves as it loads one.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace hal::rygar
{
class ModelFile
{
protected:
    explicit ModelFile(std::vector<uint8_t> file) : f_(std::move(file)) {}
    bool Fits(uint32_t at, uint32_t n) const { return at <= f_.size() && f_.size() - at >= n; }
    uint32_t At(uint32_t at) const { uint32_t v = 0; if (Fits(at, 4)) memcpy(&v, &f_[at], 4); return v; }
    uint32_t Half(uint32_t at) const { return At(at) & 0xFFFF; }
    void Set(uint32_t at, uint32_t v) { memcpy(&f_[at], &v, 4); }
    static void Add(std::vector<uint8_t>& to, uint32_t v) { const uint8_t b[4] = { uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24) }; to.insert(to.end(), b, b + 4); }
    static void Compact(std::vector<uint8_t>& to, uint32_t v)
    {
        if (v >= 0x4000)
            to.insert(to.end(), { uint8_t(0xC0 | v >> 24), uint8_t(v >> 16), uint8_t(v >> 8) });
        else if (v >= 0x80)
            to.push_back(uint8_t(0x80 | v >> 8));
        to.push_back(uint8_t(v));
    }
    bool Compact(uint32_t& at, uint32_t& v) const
    {
        if (!Fits(at, 4))
            return false;
        const uint8_t* b = &f_[at];
        const uint32_t n = b[0] < 0x80 ? 1 : b[0] & 0x40 ? 4 : 2;
        v = n == 1 ? b[0] : n == 2 ? (b[0] & 0x7Fu) << 8 | b[1] : (b[0] & 0x3Fu) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
        at += n;
        return true;
    }
    // the list of a set of places as it stands at the end of a model: its size, kind 3, from 0, how many, the first; then the steps, up to 128 at a time
    static std::vector<uint8_t> List(std::vector<uint32_t> places)
    {
        std::sort(places.begin(), places.end());
        places.erase(std::unique(places.begin(), places.end()), places.end());
        std::vector<uint8_t> tail, list;
        Compact(tail, 3), Compact(tail, 0), Compact(tail, uint32_t(places.size())), Compact(tail, places[0]);
        for (size_t i = 1; i < places.size();)
        {
            const size_t n = std::min<size_t>(places.size() - i, 128);
            tail.push_back(uint8_t(n - 1));
            for (size_t k = 0; k < n; k++, i++)
                Compact(tail, places[i] - places[i - 1]);
        }
        tail.push_back(0);
        Add(list, uint32_t(8 + tail.size())), Add(list, 0xE4859D6D);
        list.insert(list.end(), tail.begin(), tail.end());
        list.resize(list.size() + 8);
        return list;
    }
    bool Places(uint32_t end, std::vector<uint32_t>& to) const // reads it
    {
        for (uint32_t at = end + 8, kind, from, n, v;;)
        {
            if (!Compact(at, kind) || (kind && kind != 3))
                return false;
            if (!kind)
                return !to.empty();
            if (!Compact(at, from) || !Compact(at, n) || !Compact(at, v) || !n || n > f_.size() / 4)
                return false;
            to.push_back(v);
            for (uint32_t left = n - 1; left;)
            {
                if (!Fits(at, 1))
                    return false;
                const uint32_t k = f_[at++], count = k >= 0x80 ? k - 0x7F : k + 1;
                uint32_t step = 0;
                if (count > left || (k >= 0x80 && !Compact(at, step)))
                    return false;
                for (uint32_t i = 0; i < count; i++)
                {
                    if (k < 0x80 && !Compact(at, step))
                        return false;
                    to.push_back(v += step);
                }
                left -= count;
            }
        }
    }
    std::vector<uint8_t> f_;
};
}
