#pragma once
// The cup that turns over the finish line (race/trophy.mdl: gold, silver and bronze) with a fourth colour, azure, for a full
// lap's platinum: made from the player's own disc. A file of another shape is left as it is.
#include "hal/rygar/model_file.h"

namespace hal::rygar
{
inline void Azure(uint8_t* rgb, float light) // light 0..1 over deep blue, azure and ice
{
    static constexpr float kRamp[5][3] = { { 8, 18, 52 }, { 24, 78, 165 }, { 64, 138, 215 }, { 128, 190, 236 }, { 232, 246, 255 } };
    light = std::clamp(light, 0.0f, 1.0f) * 4;
    const int at = std::min(int(light), 3);
    for (int k = 0; k < 3; k++)
        rgb[k] = uint8_t(kRamp[at][k] + (kRamp[at + 1][k] - kRamp[at][k]) * (light - float(at)) + 0.5f);
}
inline float Light(const uint8_t* rgb) { return 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2]; }

class CupModel : ModelFile
{
public:
    explicit CupModel(std::vector<uint8_t> file) : ModelFile(std::move(file)) {}
    // "": f() has four colours; or what is not as expected
    const char* AddAzure()
    {
        if (f_.size() < 0x9000 || memcmp(f_.data(), "MDLS", 4))
            return "not a model";
        const uint32_t end = At(4), list = At(0x44);
        if (At(0x2C) != 3 || At(0x60) != 0x140 || At(0x14C) || !Fits(list, 4) || !Fits(At(list), 4))
            return "not three colours";
        const uint32_t tex = At(At(list)); // its pictures, up to the list of its addresses at the end
        if (tex >= end || !Fits(end, 8) || end - tex < 0x60 + 7168 || memcmp(&f_[tex], "Tex1", 4))
            return "no pictures";
        const uint32_t moves = At(tex + 0x1C), colours = At(tex + 0x20);
        if (Half(tex + 0x12) != 28 || Half(tex + 0x14) != 1 || Half(tex + 0x16) != 3 || moves != 0x58 || colours > end - tex - 40 || At(tex + colours) != 3)
            return "other pictures";
        // three uploads: gold's and silver's colours side by side, the shine, bronze's colours; azure's go after them
        static constexpr uint32_t kSize[4] = { 4096, 2048, 1024, 1024 };
        uint32_t from[3], to[3], shape[3];
        for (uint32_t i = 0; i < 3; i++)
        {
            from[i] = At(tex + moves + i * 12), to[i] = At(tex + moves + i * 12 + 4), shape[i] = At(tex + moves + i * 12 + 8);
            if ((shape[i] & 0xFFFF) * (shape[i] >> 16) * 4 != kSize[i] || from[i] > end - tex - kSize[i])
                return "other pictures";
        }
        const uint8_t* const both = &f_[tex + from[0]];
        const auto silver = [&](int i) { return both + (i / 16 * 32 + 16 + i % 16) * 4; };
        float top = 1;
        for (int i = 0; i < 256; i++)
            top = std::max(top, Light(silver(i)));
        uint8_t azure[1024];
        for (int i = 0; i < 256; i++)
            Azure(azure + i * 4, Light(silver(i)) / top), azure[i * 4 + 3] = 0x80;

        std::vector<uint8_t> t(f_.begin() + tex, f_.begin() + tex + moves);
        for (uint32_t i = 0, data = 0x90; i < 4; data += kSize[i++])
            Add(t, data), Add(t, i < 3 ? to[i] : (to[2] & ~0x3FFFu) | 0x1C), Add(t, shape[std::min(i, 2u)]);
        t.resize(0x90);
        for (int i = 0; i < 3; i++)
            t.insert(t.end(), f_.begin() + tex + from[i], f_.begin() + tex + from[i] + kSize[i]);
        t.insert(t.end(), azure, azure + sizeof azure);
        t.resize((t.size() + 15) & ~size_t(15));
        const uint32_t now = uint32_t(t.size());
        Add(t, 4);
        for (uint32_t i = 0; i < 4; i++)
            Add(t, now + 20 + i * 8);
        for (uint32_t i = 0; i < 3; i++)
        {
            const uint32_t entry = At(tex + colours + 4 + i * 4);
            if (entry > end - tex - 8)
                return "other pictures";
            Add(t, At(tex + entry)), Add(t, At(tex + entry + 4));
        }
        Add(t, 1), Add(t, 0x1C << 5);
        t.resize((t.size() + 15) & ~size_t(15));
        const uint16_t blocks = 32, uploads = 4;
        const uint32_t size = uint32_t(t.size());
        memcpy(&t[0x0C], &size, 4), memcpy(&t[0x12], &blocks, 2), memcpy(&t[0x16], &uploads, 2), memcpy(&t[0x20], &now, 4);

        std::vector<uint32_t> places;
        if (!Places(end, places))
            return "other addresses";
        places.push_back(0x14C);
        const uint32_t material = At(0x140);
        f_.resize(tex);
        f_.insert(f_.end(), t.begin(), t.end());
        const uint32_t newEnd = uint32_t(f_.size());
        const std::vector<uint8_t> moved = List(places);
        f_.insert(f_.end(), moved.begin(), moved.end());
        Set(0x2C, 4), Set(0x14C, material), Set(4, newEnd), Set(0x10, uint32_t(f_.size()));
        return "";
    }
    std::vector<uint8_t>& f() { return f_; }
};
}
