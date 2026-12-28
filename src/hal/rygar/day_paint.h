#pragma once
// A course that GT4 has painted as a night (Special Stage Route 5, George V, Hong Kong), by day. Its pictures are those of a day (but
// for Route 5's houses); the night is in the colours of its corners: a quarter of the light, and the lamps' pools of it on the road and the walls. No light laid over
// the finished picture brings back what is too dark to be told there. So the corners get the light of a day while there is one, as the
// painted shadows are taken away (casters.h), and by night their own again. What lies in a tunnel keeps its lamps' light.
// The glows that are part of a course (a lamp's rays, its light on a wall) go out by day, on every course that has them.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "hal/rygar/casters.h"
#include "hal/rygar/road_place.h"

namespace hal::rygar
{
// The road that has a roof for so long that its lamps light it, by day as well: a tunnel's, not that below a bridge or beside a stand
struct Tunnels
{
    static constexpr float kCell = 8, kFrom = 6, kDeep = 24, kWide = 13; // metres: from kFrom behind a mouth to kDeep it gets as dark as it is
    struct Place
    {
        float x, y, z, top, deep;
    };
    std::unordered_map<uint64_t, std::vector<Place>> cells;
    static uint64_t Cell(int x, int z) { return uint64_t(uint32_t(x)) << 32 | uint32_t(z); }
    // 0: under the sky, 1: only its lamps light it
    float In(float x, float y, float z) const
    {
        if (cells.empty())
            return 0;
        const int cx = int(std::floor(x / kCell)), cz = int(std::floor(z / kCell));
        float best = kWide + 4, deep = 0;
        for (int k = 0; k < 25; k++)
            if (const auto at = cells.find(Cell(cx + k % 5 - 2, cz + k / 5 - 2)); at != cells.end())
                for (const Place& p : at->second)
                    if (const float away = std::hypot(p.x - x, p.z - z); away < best && y > p.y - 4 && y < p.top + 1)
                        best = away, deep = p.deep;
        return deep * std::clamp((kWide + 4 - best) / 4, 0.0f, 1.0f);
    }
};
inline Tunnels MakeTunnels(const RoadPlaces& road, const RoofMap& roofs)
{
    Tunnels out;
    if (!roofs.Any() || !(road.lap > 100))
        return out;
    const int n = int(road.lap / 4) + 1; // (pieces of the lap)
    std::vector<int> all(size_t(n), 0), under(size_t(n), 0);
    const auto piece = [&](const RoadPlace& p) { return size_t(std::clamp(int(p.along * n), 0, n - 1)); };
    for (const RoadPlace& p : road.places)
        if (p.road)
            all[piece(p)]++, under[piece(p)] += roofs.Under(p.x, p.y, p.z);
    // how far it is from each piece to the open road (one without a triangle of its own is as those round it)
    std::vector<int> inside(size_t(n), n);
    for (const int way : { 1, -1 })
        for (int k = 0, now = n; k < n * 2; k++)
        {
            const size_t i = size_t(way > 0 ? k % n : n - 1 - k % n);
            now = all[i] && under[i] * 2 < all[i] ? 0 : std::min(now + 1, n);
            inside[i] = std::min(inside[i], now);
        }
    for (const RoadPlace& p : road.places)
        if (p.road && roofs.Under(p.x, p.y, p.z))
            if (const float deep = std::clamp((inside[piece(p)] * road.lap / n - Tunnels::kFrom) / (Tunnels::kDeep - Tunnels::kFrom), 0.0f, 1.0f); deep > 0)
                out.cells[Tunnels::Cell(int(std::floor(p.x / Tunnels::kCell)), int(std::floor(p.z / Tunnels::kCell)))].push_back({ p.x, p.y, p.z, roofs.Top(p.x, p.z), deep });
    return out;
}
struct DayPaint
{
    static constexpr int kSteps = 64; // from the night to the day
    struct Corner // four bytes of the course's file, a corner's colour or one of a picture's: as GT4 has them, by night (without a painted shadow), by day
    {
        uint32_t at;
        std::array<uint8_t, 4> was, night, day;
        std::array<uint8_t, 4> At(int step) const // -1: GT4's
        {
            if (step < 0)
                return was;
            std::array<uint8_t, 4> c;
            for (size_t k = 0; k < 4; k++)
                c[k] = uint8_t(night[k] + (day[k] - night[k]) * step / kSteps);
            return c;
        }
    };
    std::vector<Corner> corners; // lit by the day
    std::vector<Corner> glows;   // out while the lamps are
    Tunnels tunnels;
    float night = 0;             // how far the course is painted as a night: 1 (Route 5), an evening .6 (Hong Kong), else 0
};
namespace daypaint
{
using namespace casters;
// Glows, by their pictures (casters::Pictures::Check)
inline constexpr uint32_t kGlows[] = {
    0x981D74B4u, 0x511F29C5u, 0x8E7AD905u, 0xDB3809C5u, 0x7F7924C5u, 0xA0A51E40u, // route5: the red lights on the roofs, the light on the hoardings, a lamp's rays, a tunnel lamp's, a cone's, a lens
    0x627689C5u, 0xE61523AEu, 0x9EE329C5u, // in the mirrors: a tunnel lamp's, those in the trees of Paris, a lamp's in Hong Kong
    0x656BE804u, 0xFBFA0320u, 0xEF5E2F95u, 0xC670E9A5u, 0x42B489C5u, 0x226B6DC5u, 0xB7D32F17u, 0x5E4F7AE8u, // paris_rally: light on walls, a lamp's, its rays, the strings of lights and of lamps, those in the trees
    0x358B7443u, 0xB1F72A18u, 0x34C4E5C9u, 0x1A0FCAE8u, 0x3ACC63DFu, // hongkong: red ones, cars', light on walls, headlights
};
// Pictures that are a night themselves: Route 5's houses, black, with lit windows
inline constexpr uint32_t kHouses[] = {
    0x6F1A9896u, 0x935CED23u, 0xC7B347D2u, 0x598526E2u, 0x70F03278u, 0x52B706E4u, 0x4C6A3DEBu, 0x020D4358u, 0x27DC81D3u, 0xB2D5B49Eu, 0xA925F011u, 0x630572ADu, // the whole course and the Clubman stage
    0x469AE2D0u, 0x825F089Fu, 0x85D13607u, 0xAC94E165u, 0xE0FED4F3u, 0x8A80EBE3u, 0x60568F57u, 0xC545A413u, 0xD025CF84u, 0x5B43E256u, 0x3D87ACCCu, 0xBC8C4898u,
    0xCF9B6796u, 0x06BE153Au, 0xE8BAABECu, 0x6A8C4618u, 0xEC9EACFFu, 0x2C07F135u, 0xFEF4BBB7u, 0x7417F2DFu, 0xFE6669C9u, // the Clubman stage
    0xDC9BC65Cu, 0x4B68BA61u, 0xD7134204u, 0xD6B51C2Bu, 0x89148240u, 0x71844E18u, 0xB35E969Bu, 0x94791287u, 0x2F9D455Au, 0x4E74744Bu, 0xF2AA393Bu, 0xBFB113AFu,
    0x685EAA7Bu, 0xA8D6AD07u, 0x10B57F96u, 0x158850DCu, 0xFA193EF8u, 0x0C608B4Du, 0x388A781Du, 0xE1A62957u, 0xCCA2800Au, 0x6C37FF61u, 0xD9BFED89u, 0xD5B0F984u, // the whole course
    0x317338F2u, 0x43942F99u, 0x7468F857u, 0xD2B125EDu, 0x5F7CC030u, // in the mirrors: here, in Paris, in Hong Kong
    0x046A2E31u, 0xF35861EFu, 0x50880389u, 0x39F887FBu, 0xB34AF6B1u, // the other side of the bay
    0x37F79928u, 0x1D030C32u, 0xE0049BE5u, 0x6F4967C0u, 0x647B04D2u, 0xC9642145u, // the end of the avenue in Paris; Hong Kong across the water, its towers
};
// The glass of its street lamps, which are lit
inline constexpr uint32_t kGlass[] = { 0xA25B75C1u };
inline constexpr float kLight = 100;      // a corner's by day, of 128
inline constexpr int kShadow = 22;        // what is laid over the course and no brighter than this is a shadow or a skid mark
// A colour of a house's picture by day: its walls are concrete, a window with a light behind it is a pane of glass
inline std::array<uint8_t, 4> HouseByDay(const std::array<uint8_t, 4>& c)
{
    const float r = c[0], g = c[1], b = c[2], light = r * .3f + g * .59f + b * .11f;
    const float lit = std::clamp((light - 70) / 60, 0.0f, 1.0f), warm = std::clamp((r - b - 24) / 40, 0.0f, 1.0f), pane = std::max(lit, warm);
    const float wall = 40 + 140 * std::pow(light / 255, .55f), glass[3]{ 44, 54, 66 };
    std::array<uint8_t, 4> out{ 0, 0, 0, c[3] };
    for (size_t k = 0; k < 3; k++)
        out[k] = uint8_t(std::clamp(wall * (.5f + .5f * (c[k] + 12) / (light + 12)) * (1 - pane) + (glass[k] + std::max(light - 110, 0.0f) * .12f) * pane, 0.0f, 255.0f));
    return out;
}
template <size_t N> bool Has(const uint32_t (&list)[N], uint32_t v) { return v && std::find(std::begin(list), std::end(list), v) != std::end(list); }
}
// Where the colours of a picture are in the course's models: 256, or 16. Four sixteens share a block, two rows each: csa counts the rows
struct Palettes
{
    std::span<const uint8_t> d;
    std::vector<uint32_t> from; // of each word of the GS's memory, with the set's pictures in it
    uint32_t loaded = 0;
    std::vector<uint32_t> Of(uint32_t set, uint32_t number)
    {
        std::vector<uint32_t> at;
        const uint64_t t = daypaint::Read<uint64_t>(d, set + daypaint::Read<uint32_t>(d, set + 0x18) + ((number & 0x1FF) - 1) * 0x28);
        const uint32_t format = uint32_t(t >> 20) & 63;
        if ((format != 0x14 && format != 0x13) || (t >> 51 & 15) || (t >> 55 & 1))
            return at;
        if (loaded != set)
        {
            loaded = set, from.assign(1u << 20, 0);
            const uint32_t transfers = daypaint::Read<uint16_t>(d, set + 0x16), list = set + daypaint::Read<uint32_t>(d, set + 0x1C);
            for (uint32_t k = 0; k < transfers && k < 64; k++) // (casters::Pictures::Load has found them good)
            {
                const uint32_t one = list + k * 12, data = set + daypaint::Read<uint32_t>(d, one), w = daypaint::Read<uint16_t>(d, one + 8), h = daypaint::Read<uint16_t>(d, one + 10);
                for (uint32_t y = 0; y < h; y++)
                    for (uint32_t x = 0; x < w; x++)
                        from[gsmem::Addr32(daypaint::Read<uint16_t>(d, one + 4), daypaint::Read<uint16_t>(d, one + 6), x, y) / 4] = data + (y * w + x) * 4;
            }
        }
        const uint32_t block = uint32_t(t >> 37) & 0x3FFF, part = uint32_t(t >> 56) & 31;
        for (uint32_t i = 0; i < (format == 0x13 ? 256u : 16u); i++)
            if (const uint32_t place = from[format == 0x13 ? gsmem::Addr32(block, 1, i & 15, i >> 4) / 4 : gsmem::Addr32(block, 1, (i & 7) + (part & 1) * 8, (i >> 3) + (part >> 1) * 2) / 4])
                at.push_back(place);
        return at;
    }
};
// GT4's own rule for its cars' light tells: src/game/runtime/rygar_scene.c, own_night
inline float PaintedNight(std::span<const uint8_t> file, uint32_t scene)
{
    if (!scene)
        return 0;
    const float light = roofs::Read<float>(file, scene + 0xE0);
    return light < .13f ? 1 : light < .26f && (roofs::Read<uint32_t>(file, scene + 0x10) & 0x200000) ? .6f : 0;
}
// file: the course's. shadows: what it has painted (MakeCasters); its corners that the day lights too are taken over from there
inline DayPaint MakeDayPaint(std::span<const uint8_t> file, const RoadPlaces& road, const RoofMap& roofs, Casters& shadows)
{
    using namespace daypaint;
    DayPaint out;
    out.tunnels = MakeTunnels(road, roofs);
    if (CourseModels(file).empty() || !shadows.scene)
        return out;
    out.night = PaintedNight(file, shadows.scene);
    if (!(out.night > 0))
        return out;
    std::unordered_map<uint32_t, size_t> taken;
    std::unordered_set<uint32_t> moved;
    for (size_t i = 0; i < shadows.paint.size(); i++)
        taken.emplace(shadows.paint[i].at, i);
    for (const uint32_t which : { 4u, 0x14u, 0x58u }) // the course, what its mirrors show of it, what is far away
    {
        const std::span<const uint8_t> d = CourseModels(file, which);
        if (d.empty())
            continue;
        const uint32_t base = uint32_t(d.data() - file.data());
        std::unordered_map<uint32_t, std::vector<Matrix>> places; // of the shapes that a program puts somewhere: a lamp may stand at fifty
        for (const Drawn& s : DrawnShapes(d))
            if (s.placed)
                places[s.shape].push_back(s.at);
        std::vector<Shape> shapes = Shapes(d);
        std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& b) { return a.set < b.set; }); // (one set is unpacked at a time)
        Pictures pictures{ d, {} };
        std::unordered_map<uint64_t, uint32_t> checks;
        Palettes palettes{ d, {} };
        std::unordered_set<uint32_t> been, coloured;
        for (const Shape& s : shapes)
        {
            if (!been.insert(s.shape).second)
                continue;
            const auto placed = places.find(s.shape);
            ShapePackets(d, s.shape, [&](const Packet& p) {
                if (!p.colours || p.colourSize != 4)
                    return;
                const auto [check, fresh] = checks.try_emplace(uint64_t(s.set) << 9 | (p.texture & 0x1FF), 0u);
                if (fresh && s.set)
                {
                    check->second = pictures.Check(s.set, p.texture);
                    if (Has(kHouses, check->second))
                        for (const uint32_t at : palettes.Of(s.set, p.texture))
                            if (coloured.insert(at).second)
                            {
                                const std::array<uint8_t, 4> c{ d[at], d[at + 1], d[at + 2], d[at + 3] };
                                out.corners.push_back({ base + at, c, c, HouseByDay(c) });
                            }
                }
                if (which == 0x58) // (its corners are for the haze)
                    return;
                const bool glow = Has(kGlows, check->second), glass = Has(kGlass, check->second), laid = s.blended && s.noDepth;
                if (laid && !s.onlyColour && !glow)
                    return;
                const size_t n = p.v.size();
                for (size_t k = 0; k < (p.coloursTo ? n * 2 : n); k++)
                {
                    const size_t i = k % n;
                    const uint32_t at = uint32_t((k < n ? p.colours : p.coloursTo) + i * 4);
                    const std::array<uint8_t, 4> was{ d[at], d[at + 1], d[at + 2], d[at + 3] };
                    const int most = std::max({ was[0], was[1], was[2] });
                    const auto shadow = taken.find(base + at);
                    if (shadow != taken.end() && shadows.paint[shadow->second].now[3] != was[3])
                        continue; // (it is taken away)
                    if (!glow && (laid ? most < kShadow : most < 2))
                        continue;
                    const Point& v = p.v[i];
                    if (!(std::fabs(v.x) < 2e4f && std::fabs(v.y) < 5e3f && std::fabs(v.z) < 2e4f))
                        continue;
                    float sky = 1; // (one that stands under the sky anywhere is lit by it)
                    if (placed == places.end())
                        sky -= out.tunnels.In(v.x, v.y, v.z);
                    else
                    {
                        float in = 1;
                        for (const Matrix& m : placed->second)
                            if (const Point q = m.At(v); in > 0)
                                in = std::min(in, out.tunnels.In(q.x, q.y, q.z));
                        sky -= in;
                    }
                    if (sky <= 0)
                        continue;
                    DayPaint::Corner c{ base + at, was, was, {} };
                    if (shadow != taken.end())
                        c.night = shadows.paint[shadow->second].now, moved.insert(c.at);
                    const float light = glow ? 0 : glass ? kLight * .3f : kLight;
                    for (size_t a = 0; a < 4; a++)
                    {
                        const float to = a == 3 ? (glow ? 0.0f : float(c.night[3])) : light;
                        c.day[a] = uint8_t(std::lround(c.night[a] + (to - c.night[a]) * sky));
                    }
                    (glow ? out.glows : out.corners).push_back(c);
                }
            });
        }
    }
    // the rays round Route 5's lamps, which turn to whoever looks: all of them have three sets of four colours
    if (const uint32_t at = Read<uint32_t>(file, 0x78); at && at < file.size() && file.size() - at > 0x40 && !memcmp(&file[at], "BLBd", 4))
    {
        std::unordered_set<uint32_t> been;
        const std::span<const uint8_t> b = file.subspan(at);
        for (uint32_t i = 0; i < Read<uint16_t>(b, 0x14); i++)
            if (const uint32_t c = Read<uint32_t>(b, Read<uint32_t>(b, 0x24) + i * 16 + 12); c && c < b.size() && b.size() - c >= 16 && been.insert(c).second)
                for (uint32_t k = c; k < c + 16; k += 4)
                {
                    const std::array<uint8_t, 4> was{ b[k], b[k + 1], b[k + 2], b[k + 3] };
                    out.glows.push_back({ at + k, was, was, {} });
                }
    }
    std::erase_if(shadows.paint, [&](const Casters::Paint& p) { return moved.count(p.at) != 0; });
    return out;
}
}
