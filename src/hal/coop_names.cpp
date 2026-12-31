// GT Mode co-op: the pictures of the names over the players' cars (src/game/runtime/coop_names.c): small white letters
// with a soft dark edge, and under them a point in the colour the player has in the lobby.
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <mutex>

#include "hal/coop.h"
#include "hal/game_abi.h"
#include "hal/dial_art.h"
#include "host/boot_screen.h"

extern "C" float GT4_GAME_ABI gt4_dial_px(void); // texels a HUD unit

namespace
{
constexpr float kLetters = 10, kSide = 3, kTop = 2, kPoint = 4; // HUD units: the font's height, the room round it, the point's
constexpr uint32_t kMost = 14;                                 // names kept: more than a session's seats
struct Made { std::string name; uint32_t colour; float w, h; std::shared_ptr<const hal::GsTexture> t; };
std::mutex g_mu;
std::map<uint32_t, Made> g_made; // by what the TEX0 carries

Made Make(const std::string& name, uint32_t colour)
{
    const float s = gt4_dial_px();
    uint32_t tw = 0, th = 0;
    std::vector<uint8_t> in;
    CoopNameMask(name.c_str(), kLetters * s, tw, th, in);
    const int side = int(kSide * s), top = int(kTop * s), point = int(kPoint * s), edge = std::max(1, int(std::lround(1.1f * s)));
    const int w = int(tw) + 2 * side, h = int(th) + top + point + 1;
    std::vector<float> ink(size_t(w) * h, 0.0f), mark(ink.size(), 0.0f), dark(ink.size(), 0.0f);
    for (int y = 0; y < int(th); y++)
        for (int x = 0; x < int(tw); x++)
            ink[size_t(y + top) * w + x + side] = float(in[size_t(y) * tw + x]) / 255;
    for (int y = 0; y < point; y++) // a small triangle, its tip down
        for (int x = 0; x < w; x++)
        {
            const float half = (float(point - y) - 0.5f) * 0.8f, off = std::fabs(float(x) + 0.5f - float(w) / 2);
            mark[size_t(h - 1 - point + y) * w + x] = std::clamp(half - off + 0.5f, 0.0f, 1.0f);
        }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            for (int j = std::max(0, y - edge); j <= std::min(h - 1, y + edge); j++)
                for (int i = std::max(0, x - edge); i <= std::min(w - 1, x + edge); i++)
                {
                    const float far = std::hypot(float(i - x), float(j - y)) / float(edge + 1);
                    float& d = dark[size_t(y) * w + x];
                    if (far < 1)
                        d = std::max(d, std::max(ink[size_t(j) * w + i], mark[size_t(j) * w + i]) * (1 - far * far) * 0.6f);
                }
    auto t = std::make_shared<hal::GsTexture>();
    t->w = std::bit_ceil(uint32_t(w)), t->h = std::bit_ceil(uint32_t(h)); // (as a TEX0 can say)
    t->pixels.assign(size_t(t->w) * t->h, 0);
    for (size_t i = 0; i < ink.size(); i++)
    {
        const float top_ = std::max(ink[i], mark[i]), a = top_ + dark[i] * (1 - top_), k = a > 0 ? 1 / a : 0;
        uint32_t px = uint32_t(a * 255 + 0.5f) << 24;
        for (int c = 0; c < 3; c++)
        {
            const float lit = ink[i] >= mark[i] ? 245.0f : float(colour >> (c * 8) & 255);
            px |= uint32_t(std::min(lit * top_ * k, 255.0f) + 0.5f) << (c * 8);
        }
        t->pixels[i / size_t(w) * t->w + i % size_t(w)] = px;
    }
    hal::HashTexture(*t);
    return { name, colour, float(w) / s, float(h) / s, std::move(t) };
}
}

std::shared_ptr<const hal::GsTexture> CoopNameTexture(uint32_t which)
{
    std::lock_guard lock(g_mu);
    const auto it = g_made.find(which);
    return it == g_made.end() ? nullptr : it->second.t;
}

// The game, before it draws a name: its TEX0, its size in HUD units and how much of the texture it is; made when it is new
extern "C" uint64_t GT4_GAME_ABI gt4_coop_name_tex0(int id, float* w, float* h, float* u, float* v)
{
    std::string name;
    uint32_t colour = 0;
    if (!CoopCarName(id, name, colour))
        return 0;
    std::lock_guard lock(g_mu);
    static uint32_t next = 0;
    uint32_t which = 0;
    for (const auto& [n, m] : g_made)
        if (m.name == name && m.colour == colour)
            which = n;
    if (!which)
    {
        which = ++next & 0x3FFF;
        if (g_made.size() >= kMost)
            g_made.erase(g_made.begin());
        g_made[which] = Make(name, colour);
    }
    const Made& m = g_made[which];
    const float s = gt4_dial_px();
    *w = m.w, *h = m.h, *u = m.w * s / float(m.t->w), *v = m.h * s / float(m.t->h);
    return uint64_t(hal::kDialName | 0x3F << 20) | uint64_t(std::bit_width(m.t->w) - 1 | (std::bit_width(m.t->h) - 1) << 4 | 1 << 8) << 26 | uint64_t(which) << 37;
}
