#pragma once
// What throws shadows on a course, and the shadows GT4 has painted on it. Its sun never moves, so its shadows are flat dark shapes laid
// over the road and the walls (blended, without a depth). With a sun that does move, and at night, they lie where nothing throws them:
// they are found here and taken away, and src/host/castshadow.cpp draws real ones from what stands on the course.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <span>
#include <unordered_map>
#include <vector>

#include "hal/gs_mem.h"
#include "hal/rygar/roofs.h"

namespace hal::rygar
{
struct Casters
{
    static constexpr int kSide = 64;   // a leaf picture's width and height
    static constexpr float kCell = 96; // metres of a piece's side
    struct Leaf // a corner of what is drawn with an alpha test: leaves, fences, nets
    {
        float x, y, z, u, v;
        uint32_t picture;
    };
    struct Piece
    {
        float low[3], high[3];
        uint32_t first, count; // corners
        bool far_ = false;     // of the hills and houses round the course, not of the course
    };
    std::vector<roofs::Point> solid; // three corners a triangle, piece by piece
    std::vector<Leaf> leaves;
    std::vector<Piece> solidPieces, leafPieces;
    std::vector<uint8_t> pictures;   // kSide * kSide a picture: how much of it is there
    uint32_t pictureCount = 0;
    float sun[3]{};                  // towards GT4's own, which the painted shadows are of; all 0: the course has none
    struct Paint // four bytes of the course's file: a corner's colour, and what it is without the shadow
    {
        uint32_t at;
        std::array<uint8_t, 4> was, now;
    };
    std::vector<Paint> paint;
    uint32_t scene = 0;              // the light's place in the file (Env0), 0: none
    // The hills painted on the course's sky (Mid-Field's): how high they are, radians, all the way round from z towards x. Empty: none
    static constexpr int kHills = 720;
    std::vector<float> hills;
    // GT4's roads shine by day where one looks towards the sun (RacePS2Base__render_reflection): this bright, and as much as a map of
    // the course says, seen from above. 0: GT4's own stays
    float shine[3]{};
    float shineX = 0, shineZ = 0, shineCell = 0;
    int shineW = 0, shineH = 0;
    std::vector<uint8_t> shineMap;
    size_t paintedTextures = 0, paintedRoad = 0, trees = 0; // paintedRoad: corners of the road itself
};

namespace casters
{
using namespace roofs;
// The light GT4's scene has ("Env0" of the course's file), its sun's direction at +0xAD0
inline bool Sun(std::span<const uint8_t> file, float to[3], uint32_t& scene)
{
    for (uint32_t k = 0; k < 64; k++)
        if (const uint32_t at = Read<uint32_t>(file, k * 4); at && at < file.size() && file.size() - at > 0xADC && !memcmp(&file[at], "Env0", 4))
        {
            scene = at;
            float l = 0;
            for (int a = 0; a < 3; a++)
                to[a] = Read<float>(file, at + 0xAD0 + size_t(a) * 4), l += to[a] * to[a];
            if (!(l > 1e-6f && l < 1e12f) || !(Read<uint32_t>(file, at + 0x10) & 0x800)) // (0x800: it throws shadows)
                break;
            for (int a = 0; a < 3; a++)
                to[a] /= std::sqrt(l);
            return to[1] > .05f;
        }
    to[0] = to[1] = to[2] = 0;
    return false;
}
// How much of each part of a picture is there (its alpha), kSide x kSide. set: a "Tex1" (src/host/boot_screen.cpp has its layout)
struct Pictures
{
    std::span<const uint8_t> d;
    std::vector<uint8_t> memory;
    uint32_t loaded = 0;
    bool Load(uint32_t set)
    {
        if (set == loaded)
            return true;
        loaded = 0;
        if (set >= d.size() || d.size() - set < 0x20 || memcmp(&d[set], "Tex1", 4))
            return false;
        memory.assign(4u << 20, 0);
        const uint32_t transfers = Read<uint16_t>(d, set + 0x16), list = set + Read<uint32_t>(d, set + 0x1C);
        for (uint32_t k = 0; k < transfers && k < 64; k++)
        {
            const uint32_t from = set + Read<uint32_t>(d, list + k * 12), bp = Read<uint16_t>(d, list + k * 12 + 4), bw = Read<uint16_t>(d, list + k * 12 + 6), w = Read<uint16_t>(d, list + k * 12 + 8), h = Read<uint16_t>(d, list + k * 12 + 10);
            if (from > d.size() || uint64_t(w) * h * 4 > d.size() - from)
                return false;
            for (uint32_t y = 0; y < h; y++)
                for (uint32_t x = 0; x < w; x++)
                    memcpy(&memory[gsmem::Addr32(bp, bw, x, y)], &d[from + (size_t(y) * w + x) * 4], 4);
        }
        loaded = set;
        return true;
    }
    struct One
    {
        uint32_t bp, bw, format, w, h, colours;
    };
    bool Find(uint32_t set, uint32_t number, One& o)
    {
        number = (number & 0x1FF) - 1;
        if (!Load(set) || number >= Read<uint16_t>(d, set + 0x14))
            return false;
        const uint64_t t = Read<uint64_t>(d, set + Read<uint32_t>(d, set + 0x18) + number * 0x28);
        o = { uint32_t(t & 0x3FFF), uint32_t(t >> 14) & 63, uint32_t(t >> 20) & 63, 1u << std::min(10u, uint32_t(t >> 26) & 15), 1u << std::min(10u, uint32_t(t >> 30) & 15), uint32_t(t >> 37) & 0x3FFF };
        return o.format == 0 || o.format == 0x13 || o.format == 0x14;
    }
    uint32_t Texel(const One& o, uint32_t x, uint32_t y) const
    {
        uint32_t c = gsmem::ReadPixel(memory.data(), o.format, o.bp, o.bw, x, y);
        if (!o.format)
            return c;
        if (o.format == 0x13)
            c = (c & 0xE7) | (c & 8) << 1 | (c & 16) >> 1;
        return gsmem::Load32(memory.data(), gsmem::Addr32(o.colours, 1, o.format == 0x13 ? c & 15 : c & 7, o.format == 0x13 ? c >> 4 : c >> 3));
    }
    // A picture's check value, the same on every course that has it; 0: none
    uint32_t Check(uint32_t set, uint32_t number)
    {
        One o;
        if (!Find(set, number, o))
            return 0;
        uint32_t h = 2166136261u;
        for (uint32_t y = 0; y < 32; y++)
            for (uint32_t x = 0; x < 32; x++)
                h = (h ^ Texel(o, x * o.w / 32, y * o.h / 32)) * 16777619u;
        return h ? h : 1;
    }
    // number: as a packet has it, which counts them from 1 (0: none) and has something else in its upper bits. black: whether what there
    // is of it has no light at all, whatever the colour it is drawn with
    bool Alpha(uint32_t set, uint32_t number, uint8_t* to, bool* black = nullptr)
    {
        One o;
        if (!Find(set, number, o))
            return false;
        const uint32_t w = o.w, h = o.h;
        constexpr uint32_t side = Casters::kSide;
        std::array<uint32_t, side * side> sum{}, count{};
        uint64_t light = 0, all = 0;
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++)
            {
                const uint32_t c = Texel(o, x, y);
                const size_t i = size_t(y * side / h) * side + x * side / w;
                const uint32_t there = std::min(255u, (c >> 24) * 2);
                sum[i] += there, count[i]++;
                light += uint64_t(there) * std::max({ c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF }), all += there;
            }
        if (black)
            *black = all && light < all * 12;
        for (uint32_t y = 0; y < side; y++) // (a small picture has fewer: each of its own spreads over the places it covers)
            for (uint32_t x = 0; x < side; x++)
            {
                const size_t i = h >= side && w >= side ? size_t(y) * side + x : size_t((y * std::min(h, side) / side) * side / std::min(h, side)) * side + (x * std::min(w, side) / side) * side / std::min(w, side);
                to[size_t(y) * side + x] = uint8_t(count[i] ? sum[i] / count[i] : 255);
            }
        return true;
    }
};
// One that a course's program draws, as Drawn has it, and the pictures it is drawn with
struct Shape
{
    uint32_t shape;
    bool tested, blended, noDepth, onlyColour;
    uint32_t set; // the Tex1's place in the file's model set, 0: none
};
// The shapes of a course's model set. Its programs are short and straight (a few turn at a distance): each step is read once, in its order
inline std::vector<Shape> Shapes(std::span<const uint8_t> d)
{
    std::vector<Shape> out;
    const uint32_t models = Read<uint32_t>(d, 0x38), shapes = Read<uint32_t>(d, 0x3C), count = Read<uint16_t>(d, 0x18), sets = Read<uint32_t>(d, Read<uint32_t>(d, 0x44));
    for (uint32_t i = 0; i < Read<uint16_t>(d, 0x16); i++)
    {
        const uint32_t start = Read<uint32_t>(d, models + i * 0x28 + 0x18);
        if (!start)
            continue;
        Shape s{};
        for (const auto& [at, step] : mods::ReadProgram(d, start))
            switch (step.op)
            {
            case 0x1A: s.blended = false; break;
            case 0x1B: s.blended = true; break;
            case 0x1C: s.tested = (step.value & 0xFF) != 1; break;
            case 0x24: s.onlyColour = Read<uint32_t>(d, at + 1) == 0xFF000000u; break;
            case 0x25: s.noDepth = true; break;
            case 0x26: s.noDepth = false; break;
            case 0x2B: case 0x2C: s.set = sets ? Read<uint32_t>(d, sets + step.value * 4) : 0; break;
            case 0x04: case 0x05:
                s.shape = step.value < count ? Read<uint32_t>(d, shapes + step.value * 4) : 0;
                if (s.shape && s.shape < d.size())
                    out.push_back(s);
                break;
            }
    }
    return out;
}
// The model set in a slot of the course's file: 0x54 its sky, 0x58 the hills and houses round it, which GT4 draws behind it
inline std::span<const uint8_t> ModelsAt(std::span<const uint8_t> file, uint32_t slot)
{
    const uint32_t set = Read<uint32_t>(file, slot);
    return !set || set >= file.size() || file.size() - set < 0x70 || memcmp(file.data() + set, "MDLS", 4) ? std::span<const uint8_t>() : file.subspan(set);
}
inline Casters::Leaf LeafOf(std::span<const uint8_t> d, const Packet& p, size_t i, uint32_t picture)
{
    const float u = p.uvWhole ? float(Read<int16_t>(d, p.uv + i * 4)) / 4096 : Read<float>(d, p.uv + i * 8), v = p.uvWhole ? float(Read<int16_t>(d, p.uv + i * 4 + 2)) / 4096 : Read<float>(d, p.uv + i * 8 + 4);
    return { p.v[i].x, p.v[i].y, p.v[i].z, u, v, picture };
}
// What stands round the course: the sun goes down behind it. What of a picture isn't there (the sky over a row of trees) hides nothing, and
// neither does a haze or a cloud
inline void Round(std::span<const uint8_t> d, Casters& c, std::vector<Point>& solid, std::vector<Casters::Leaf>& leaves)
{
    Pictures pictures{ d, {} };
    std::unordered_map<uint32_t, Matrix> places;
    for (const Drawn& s : DrawnShapes(d))
        if (s.placed)
            places.emplace(s.shape, s.at);
    std::vector<Shape> shapes = Shapes(d);
    std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& b) { return a.set < b.set; });
    std::map<uint64_t, uint32_t> numbers; // of a set's picture: kNone, kAll, or its number in c.pictures
    constexpr uint32_t kNone = ~0u, kAll = ~1u;
    std::unordered_map<uint32_t, uint8_t> been;
    for (const Shape& s : shapes)
        if (been.emplace(s.shape, uint8_t(1)).second)
            ShapePackets(d, s.shape, [&](const Packet& p) {
                const auto [at, fresh] = numbers.emplace(uint64_t(s.set) << 16 | p.texture, kAll);
                if (std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide> picture; fresh && s.set && p.uv && pictures.Alpha(s.set, p.texture, picture.data()))
                {
                    const size_t there = size_t(std::count_if(picture.begin(), picture.end(), [](uint8_t v) { return v > 114; })); // (castshadow.cpp's kAlphaCut)
                    if (there * 50 < picture.size() || (there * 50 < picture.size() * 49 && c.pictureCount >= 1024))
                        at->second = kNone;
                    else if (there * 50 < picture.size() * 49)
                        at->second = c.pictureCount++, c.pictures.insert(c.pictures.end(), picture.begin(), picture.end());
                }
                if (at->second == kNone || (at->second != kAll && !p.uv))
                    return;
                const auto place = places.find(s.shape);
                size_t from = 0;
                for (const size_t corners : p.strips)
                {
                    for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                    {
                        Point t[3] = { p.v[i], p.v[i + 1], p.v[i + 2] };
                        bool sane = true;
                        for (Point& q : t)
                        {
                            if (place != places.end())
                                q = place->second.At(q);
                            sane = sane && std::fabs(q.x) < 5e4f && std::fabs(q.y) < 5e3f && std::fabs(q.z) < 5e4f;
                        }
                        if (!sane)
                            continue;
                        if (at->second == kAll)
                            solid.insert(solid.end(), t, t + 3);
                        else
                            for (size_t k = 0; k < 3; k++)
                            {
                                Casters::Leaf l = LeafOf(d, p, i + k, at->second);
                                l.x = t[k].x, l.y = t[k].y, l.z = t[k].z;
                                leaves.push_back(l);
                            }
                    }
                    from += corners;
                }
            });
}
// Hills in the sky itself: pictures all round, whose upper part isn't there. GT4 draws its sun over them
inline std::vector<float> HillsOf(std::span<const uint8_t> d)
{
    constexpr int kUp = 300; // a tenth of a degree each, from -5
    std::vector<uint8_t> there;
    Pictures pictures{ d, {} };
    std::map<uint64_t, std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide>> known;
    std::vector<Shape> shapes = Shapes(d);
    std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& b) { return a.set < b.set; });
    std::unordered_map<uint32_t, uint8_t> been;
    for (const Shape& s : shapes)
        if (s.set && been.emplace(s.shape, uint8_t(1)).second)
            ShapePackets(d, s.shape, [&](const Packet& p) {
                if (!p.uv)
                    return;
                const auto [at, fresh] = known.try_emplace(uint64_t(s.set) << 16 | p.texture);
                auto& picture = at->second;
                if (fresh)
                {
                    if (!pictures.Alpha(s.set, p.texture, picture.data()))
                        picture.fill(0);
                    const auto count = [&](auto&& is) { return size_t(std::count_if(picture.begin(), picture.end(), is)); };
                    if (count([](uint8_t v) { return v < 8; }) * 50 < picture.size() || count([](uint8_t v) { return v >= 240; }) * 10 < picture.size())
                        picture.fill(0); // (the sky, and its clouds)
                }
                if (picture == std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide>{})
                    return;
                size_t from = 0;
                for (const size_t corners : p.strips)
                {
                    for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                    {
                        const Casters::Leaf t[3] = { LeafOf(d, p, i, 0), LeafOf(d, p, i + 1, 0), LeafOf(d, p, i + 2, 0) };
                        const auto way = [](const Casters::Leaf& l) { return Point{ std::atan2(l.x, l.z), std::atan2(l.y, std::hypot(l.x, l.z)), 0 }; };
                        const Point a = way(t[0]), b = way(t[1]), e = way(t[2]);
                        const auto turn = [](float v) { return std::fabs(std::remainder(v, 6.2831853f)); };
                        const float wide = std::max({ turn(a.x - b.x), turn(b.x - e.x), turn(e.x - a.x) }), high = std::max({ std::fabs(a.y - b.y), std::fabs(b.y - e.y), std::fabs(e.y - a.y) });
                        if (!(wide < 3 && high < 1.6f) || std::max({ a.y, b.y, e.y }) < 0)
                            continue;
                        there.resize(size_t(kUp) * Casters::kHills);
                        const int n = std::clamp(int(std::max(wide * Casters::kHills / 6.2831853f, high * 573) * 1.6f), 2, 400);
                        for (int x = 0; x <= n; x++)
                            for (int y = 0; x + y <= n; y++)
                            {
                                const float u = float(x) / n, v = float(y) / n, w = 1 - u - v;
                                const auto mix = [&](float Casters::Leaf::* m) { return t[0].*m * w + t[1].*m * u + t[2].*m * v; };
                                const auto part = [](float f) { const float k = (f - std::floor(f)) * Casters::kSide; return k > 0 && k < Casters::kSide ? size_t(k) : size_t(0); };
                                if (picture[part(mix(&Casters::Leaf::v)) * Casters::kSide + part(mix(&Casters::Leaf::u))] < 128)
                                    continue;
                                const Point at_ = way({ mix(&Casters::Leaf::x), mix(&Casters::Leaf::y), mix(&Casters::Leaf::z), 0, 0, 0 });
                                if (const int up = int((at_.y * 57.29578f + 5) * 10); up >= 0 && up < kUp)
                                    there[size_t(up) * Casters::kHills + size_t(int((at_.x / 6.2831853f + 1) * Casters::kHills)) % Casters::kHills] = 1;
                            }
                    }
                    from += corners;
                }
            });
    std::vector<float> hills;
    if (there.empty())
        return hills;
    for (int way = 0; way < Casters::kHills; way++) // from the horizon up, as far as they go on
    {
        float top = -1;
        for (int up = 0, none = 0; up < kUp && (none < 15 || up < 60); up++)
            if (there[size_t(up) * Casters::kHills + size_t(way)])
                top = (up + 1) * .1f - 5, none = 0;
            else
                none++;
        hills.push_back(top / 57.29578f);
    }
    if (std::all_of(hills.begin(), hills.end(), [](float v) { return v <= 0; }))
        hills.clear();
    return hills;
}
struct Corner
{
    Point p;
    uint32_t at = 0; // where its colour is
    int texture = 0; // the set's place and the picture's number
};
}

// file: the course's. without: pictures (Pictures::Check) that something else stands for (lamp_models.h): their leaves throw no shadow
inline Casters MakeCasters(std::span<const uint8_t> file, std::span<const uint32_t> without = {})
{
    using namespace casters;
    Casters c;
    const std::span<const uint8_t> d = CourseModels(file);
    if (d.empty())
        return c;
    const bool sunny = Sun(file, c.sun, c.scene);
    const auto sane = [](const Point& p) { return std::fabs(p.x) < 2e4f && std::fabs(p.y) < 5e3f && std::fabs(p.z) < 2e4f; };
    Pictures pictures{ d, {} };
    std::map<uint64_t, uint32_t> numbers; // of a set's picture, in c.pictures
    std::vector<Triangle> solid;
    std::vector<Casters::Leaf> leaves;
    std::vector<uint32_t> painted;
    std::unordered_map<uint32_t, uint8_t> been;
    std::vector<Shape> shapes = Shapes(d);
    for (const Shape& s : shapes)
        if (s.blended && s.noDepth && s.onlyColour && been.emplace(s.shape, uint8_t(1)).second)
            painted.push_back(s.shape);
    // where a program puts a shape somewhere, roofs.h knows the place
    been.clear();
    for (const Shape& s : shapes)
        if (s.blended && s.set)
            been.emplace(s.shape, uint8_t(1));
    for (const Drawn& s : DrawnShapes(d))
        if (s.solid && !been.count(s.shape))
        {
            const size_t first = solid.size();
            ShapeTriangles(d, s.shape, solid);
            for (size_t i = first; s.placed && i < solid.size(); i++)
                for (Point& p : solid[i].p)
                    p = s.at.At(p);
        }
    std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& b) { return a.set < b.set; }); // (one set is unpacked at a time)
    been.clear();
    for (const Shape& s : shapes)
        if ((s.tested || s.blended) && !s.noDepth && s.set && been.emplace(s.shape, uint8_t(1)).second)
            ShapePackets(d, s.shape, [&](const Packet& p) {
                if (!p.uv || p.v.empty())
                    return;
                const uint64_t key = uint64_t(s.set) << 16 | p.texture;
                auto at = numbers.find(key);
                if (at == numbers.end())
                {
                    std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide> picture;
                    const bool good = c.pictureCount < 1024 && pictures.Alpha(s.set, p.texture, picture.data()) && (without.empty() || std::find(without.begin(), without.end(), pictures.Check(s.set, p.texture)) == without.end());
                    at = numbers.emplace(key, good ? c.pictureCount++ : ~0u).first;
                    if (good)
                        c.pictures.insert(c.pictures.end(), picture.begin(), picture.end());
                }
                if (at->second == ~0u)
                    return;
                const auto corner = [&](size_t i) { return LeafOf(d, p, i, at->second); };
                size_t from = 0;
                for (const size_t corners : p.strips)
                {
                    for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                        if (sane(p.v[i]) && sane(p.v[i + 1]) && sane(p.v[i + 2]))
                            leaves.push_back(corner(i)), leaves.push_back(corner(i + 1)), leaves.push_back(corner(i + 2));
                    // A tree is a flat picture that stands upright: with the sun in its plane it would throw no more than a line. It gets
                    // another one across it. (A fence is a picture too, but goes on to its edges and past them)
                    if (corners >= 4 && from + corners <= p.v.size())
                    {
                        Casters::Leaf side[4] = { corner(from), corner(from + 1), corner(from + corners - 2), corner(from + corners - 1) }; // left, and right
                        if (corners == 4 && std::fabs(side[0].y - side[1].y) < std::fabs(side[0].y - side[2].y)) // (or it goes from the top down)
                            std::swap(side[1], side[2]);
                        const float x = (side[0].x + side[1].x + side[2].x + side[3].x) / 4, z = (side[0].z + side[1].z + side[2].z + side[3].z) / 4;
                        const float wide = std::hypot(side[0].x - side[2].x, side[0].z - side[2].z), high = std::fabs(side[0].y - side[1].y);
                        const uint8_t* picture = &c.pictures[size_t(at->second) * Casters::kSide * Casters::kSide];
                        const auto there = [&](const Casters::Leaf& a, const Casters::Leaf& b) { // how much of the picture is on the line between two corners
                            float sum = 0;
                            for (int i = 0; i < 16; i++)
                            {
                                const float t = (i + .5f) / 16, u = a.u + (b.u - a.u) * t, v = a.v + (b.v - a.v) * t;
                                const auto part = [](float f) { const float k = (f - std::floor(f)) * Casters::kSide; return k > 0 && k < Casters::kSide ? int(k) : 0; }; // (or no number at all)
                                sum += picture[part(v) * Casters::kSide + part(u)];
                            }
                            return sum / (16 * 255);
                        };
                        const auto within = [&](const Casters::Leaf& a, const Casters::Leaf& b) { Casters::Leaf l = a; l.u += (b.u - a.u) * .02f, l.v += (b.v - a.v) * .02f; return l; };
                        const bool upright = std::hypot(side[0].x - side[1].x, side[0].z - side[1].z) < high * .2f && std::hypot(side[2].x - side[3].x, side[2].z - side[3].z) < high * .2f;
                        if (upright && high > 2 && high < 40 && wide > 1 && wide < high * 2.5f && there(within(side[0], side[2]), within(side[1], side[3])) < .3f && there(within(side[2], side[0]), within(side[3], side[1])) < .3f)
                        {
                            c.trees++;
                            const auto across = [&](size_t i) { Casters::Leaf l = corner(i); const float dx = l.x - x, dz = l.z - z; l.x = x - dz, l.z = z + dx; return l; };
                            for (size_t i = from; i + 2 < from + corners; i++)
                                if (sane(p.v[i]) && sane(p.v[i + 1]) && sane(p.v[i + 2]))
                                    leaves.push_back(across(i)), leaves.push_back(across(i + 1)), leaves.push_back(across(i + 2));
                        }
                    }
                    from += corners;
                }
            });
    std::erase_if(solid, [&](const Triangle& t) { return !sane(t.p[0]) || !sane(t.p[1]) || !sane(t.p[2]); });

    std::vector<Triangle> shade; // the painted shadows
    // --- which of the dark shapes are shadows ---
    // A skid mark and a shadow can have the same colour and are drawn in the same way, but a shadow has something between it and the sun.
    // Each picture they are drawn with is one or the other
    if (sunny && !painted.empty())
    {
        std::vector<Corner> corners;
        for (const uint32_t shape : painted)
            ShapePackets(d, shape, [&](const Packet& p) {
                if (!p.colours || p.colourSize != 4)
                    return;
                for (size_t i = 0; i < p.v.size(); i++)
                    if (sane(p.v[i]))
                        corners.push_back({ p.v[i], uint32_t(p.colours + i * 4), int(p.texture) });
            });
        // (a picture's number is its set's own: which set a shape is drawn with)
        std::unordered_map<uint32_t, uint32_t> sets;
        for (const Shape& s : shapes)
            sets.emplace(s.shape, s.set);
        {
            size_t k = 0;
            for (const uint32_t shape : painted)
                ShapePackets(d, shape, [&](const Packet& p) {
                    if (!p.colours || p.colourSize != 4)
                        return;
                    for (size_t i = 0; i < p.v.size(); i++)
                        if (sane(p.v[i]))
                            corners[k].texture = int(sets[shape] >> 4 << 10 ^ uint32_t(corners[k].texture)), k++;
                });
        }
        // the course as the sun sees it: how near to the sun the nearest thing is, metre by metre
        const Point L{ c.sun[0], c.sun[1], c.sun[2] };
        const float flat = std::max(std::sqrt(L.x * L.x + L.z * L.z), 1e-3f);
        const Point U{ L.z / flat, 0, -L.x / flat }, W{ L.y * U.z - L.z * U.y, L.z * U.x - L.x * U.z, L.x * U.y - L.y * U.x };
        const auto dot = [](const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (const Corner& k : corners)
            x0 = std::min(x0, dot(k.p, U)), x1 = std::max(x1, dot(k.p, U)), y0 = std::min(y0, dot(k.p, W)), y1 = std::max(y1, dot(k.p, W));
        constexpr int side = 2048;
        const float step = std::max({ (x1 - x0) / (side - 8), (y1 - y0) / (side - 8), .5f });
        std::vector<float> nearest(size_t(side) * side, -1e9f);
        const auto cover = [&](const Point& a, const Point& b, const Point& e) {
            const float px[3] = { (dot(a, U) - x0) / step + 4, (dot(b, U) - x0) / step + 4, (dot(e, U) - x0) / step + 4 }, py[3] = { (dot(a, W) - y0) / step + 4, (dot(b, W) - y0) / step + 4, (dot(e, W) - y0) / step + 4 };
            const float pz[3] = { dot(a, L), dot(b, L), dot(e, L) }, turn = (py[1] - py[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (py[0] - py[2]);
            if (std::fabs(turn) < 1e-6f)
                return;
            const int ax = std::max(int(std::ceil(std::min({ px[0], px[1], px[2] }) - .5f)), 0), bx = std::min(int(std::floor(std::max({ px[0], px[1], px[2] }) - .5f)), side - 1);
            const int ay = std::max(int(std::ceil(std::min({ py[0], py[1], py[2] }) - .5f)), 0), by = std::min(int(std::floor(std::max({ py[0], py[1], py[2] }) - .5f)), side - 1);
            for (int y = ay; y <= by; y++)
                for (int x = ax; x <= bx; x++)
                {
                    const float gx = x + .5f - px[2], gy = y + .5f - py[2], u = ((py[1] - py[2]) * gx + (px[2] - px[1]) * gy) / turn, v = ((py[2] - py[0]) * gx + (px[0] - px[2]) * gy) / turn;
                    if (u >= 0 && v >= 0 && u + v <= 1)
                    {
                        float& to = nearest[size_t(y) * side + x];
                        to = std::max(to, u * pz[0] + v * pz[1] + (1 - u - v) * pz[2]);
                    }
                }
        };
        for (const Triangle& t : solid)
            cover(t.p[0], t.p[1], t.p[2]);
        for (size_t i = 0; i + 2 < leaves.size(); i += 3)
            cover({ leaves[i].x, leaves[i].y, leaves[i].z }, { leaves[i + 1].x, leaves[i + 1].y, leaves[i + 1].z }, { leaves[i + 2].x, leaves[i + 2].y, leaves[i + 2].z });
        const auto shaded = [&](const Point& p) { // (or right beside it: the corners are at a shadow's edge)
            const int x = int((dot(p, U) - x0) / step + 4), y = int((dot(p, W) - y0) / step + 4);
            for (int k = 0; k < 9; k++)
            {
                const int i = x + k % 3 - 1, j = y + k / 3 - 1;
                if (i >= 0 && j >= 0 && i < side && j < side && nearest[size_t(j) * side + i] > dot(p, L) + 1)
                    return true;
            }
            return false;
        };
        const auto colour = [&](const Corner& k) { return std::array<uint8_t, 4>{ d[k.at], d[k.at + 1], d[k.at + 2], d[k.at + 3] }; };
        const auto dark = [](const std::array<uint8_t, 4>& v) { return std::max({ v[0], v[1], v[2] }) <= 46; };
        struct Seen
        {
            uint32_t all = 0, dark = 0, shaded = 0, blue = 0;
            uint32_t bright[3]{}, brights = 0;
            float black = 0, neutral = 0, under = 0; // square metres of its dark triangles: all, those of no other colour, what is in the shade
            bool looked = false, ink = false; // ink: the picture itself is black: dark whatever its corners say
            bool among = false;               // the black pictures of its set are shadows, taken together
        };
        std::unordered_map<int, Seen> seen;
        std::map<std::array<uint8_t, 3>, uint32_t> shadows; // the colours of what is in the shade
        std::vector<uint8_t> in(corners.size());
        for (size_t i = 0; i < corners.size(); i++)
        {
            const auto v = colour(corners[i]);
            Seen& s = seen[corners[i].texture];
            s.all++;
            if (dark(v))
                s.dark++, s.blue += v[2] > v[0] + (v[0] < 8 ? 0 : 1), s.shaded += in[i] = shaded(corners[i].p);
            else
                s.bright[0] += v[0], s.bright[1] += v[1], s.bright[2] += v[2], s.brights++;
        }
        const auto triangles = [&](auto&& each) { // of all the dark shapes: the picture, the corners and where their colours are
            for (const uint32_t shape : painted)
                ShapePackets(d, shape, [&](const Packet& p) {
                    if (!p.colours || p.colourSize != 4)
                        return;
                    const int texture = int(sets[shape] >> 4 << 10 ^ uint32_t(p.texture));
                    size_t from = 0;
                    for (const size_t n : p.strips)
                    {
                        for (size_t i = from; i + 2 < std::min(from + n, p.v.size()); i++)
                            if (sane(p.v[i]) && sane(p.v[i + 1]) && sane(p.v[i + 2]))
                                each(texture, Triangle{ { p.v[i], p.v[i + 1], p.v[i + 2] } }, uint32_t(p.colours + i * 4));
                        from += n;
                    }
                });
        };
        const auto black = [&](uint32_t at) { return dark(colour({ {}, at })) && dark(colour({ {}, at + 4 })) && dark(colour({ {}, at + 8 })); };
        {
            std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide> picture;
            for (const Shape& s : shapes) // (one set after the other)
                if (s.blended && s.noDepth && s.onlyColour && s.set)
                    ShapePackets(d, s.shape, [&](const Packet& p) {
                        const auto at = seen.find(int(sets[s.shape] >> 4 << 10 ^ uint32_t(p.texture)));
                        if (at != seen.end() && !at->second.looked)
                            at->second.looked = true, pictures.Alpha(sets[s.shape], p.texture, picture.data(), &at->second.ink);
                    });
        }
        triangles([&](int texture, const Triangle& t, uint32_t at) {
            if (!seen[texture].ink && !black(at))
                return;
            const Point &a = t.p[0], &b = t.p[1], &e = t.p[2];
            const float area = std::fabs((b.x - a.x) * (e.z - a.z) - (b.z - a.z) * (e.x - a.x)) / 2;
            int in_ = 0;
            for (int k = 0; k < 10; k++)
            {
                const float u = (k % 4 + .5f) / 4.5f, v = (1 - u) * (k / 4 + .5f) / 3;
                in_ += shaded({ a.x + (b.x - a.x) * u + (e.x - a.x) * v, a.y + (b.y - a.y) * u + (e.y - a.y) * v, a.z + (b.z - a.z) * u + (e.z - a.z) * v });
            }
            const auto v = colour({ {}, at });
            Seen& s = seen[texture];
            s.black += area, s.under += area * in_ / 10;
            if (s.ink || std::max({ v[0], v[1], v[2] }) <= 35 && v[0] <= v[2] + 4 && v[2] <= v[0] + 14)
                s.neutral += area;
        });
        // (GT4's shadows are blue but for a few courses', and nearly all of them in the shade; its rubber on the road is grey or brown,
        // and in the shade by chance: 3 to 70% of it)
        const auto shadow = [](const Seen& s) { return s.dark * 10 >= s.all * 9 && (s.shaded * 100 >= s.dark * 74 || s.blue * 10 >= s.dark * 8); };
        // Or a picture is black itself, whatever colour it is drawn with (New York's), or only a part of what it is drawn for is dark: then
        // its dark triangles are looked at, by how much road they cover. Black ones are shadows from 78% of it in the shade (the silhouettes
        // of trees), or if all the black ones of their set are together; black rubber has 76% at most. Of the others, New York's rubber
        // has 86%, as its streets are; and Hong Kong's patches of asphalt and what is written on the Nurburgring, all in the shade, are
        // brown and coloured
        constexpr float most = .88f, ofBlack = .78f;
        std::unordered_map<int, std::array<float, 2>> together;
        for (const auto& [texture, s] : seen)
            if (s.ink)
                together[texture >> 10][0] += s.black, together[texture >> 10][1] += s.under;
        for (auto& [texture, s] : seen)
            s.among = s.ink && together[texture >> 10][0] > 1000 && together[texture >> 10][1] > together[texture >> 10][0] * most;
        const auto partly = [&](const Seen& s) { return !shadow(s) && (s.among || (s.black > 100 && s.under > s.black * (s.ink ? ofBlack : most) && s.neutral > s.black * .8f)); };
        for (const auto& [texture, s] : seen)
            c.paintedTextures += shadow(s) || partly(s);
        for (const Corner& k : corners)
            if (const auto v = colour(k); dark(v) && (shadow(seen[k.texture]) || partly(seen[k.texture])))
                shadows[{ v[0], v[1], v[2] }]++;
        triangles([&](int texture, const Triangle& t, uint32_t at) {
            if (const Seen& s = seen[texture]; shadow(s) || (partly(s) && (s.ink || black(at))))
                shade.push_back(t);
        });
        const uint32_t base = uint32_t(d.data() - file.data());
        std::unordered_map<uint32_t, uint8_t> done;
        for (size_t i = 0; i < corners.size(); i++)
        {
            const Corner& k = corners[i];
            const Seen& s = seen[k.texture];
            const auto was = colour(k);
            auto now = was;
            if (shadow(s) || ((s.ink || dark(was)) && partly(s)))
                now[3] = 0; // (none of it)
            else if (dark(was) && in[i] && std::max({ was[0], was[1], was[2] }) > 8 && s.brights * 10 > s.all && shadows.count({ was[0], was[1], was[2] })) // a line that runs through a shadow
                for (int a = 0; a < 3; a++)
                    now[a] = uint8_t(s.bright[a] / s.brights);
            if (now != was && done.emplace(k.at, uint8_t(1)).second)
                c.paint.push_back({ base + k.at, was, now });
        }
        // --- shadows in the road's own colours ---
        // Those of some bridges (Autumn Ring's) are cut into the road itself: the corners inside one are dark, and at its
        // edge each place has two of the same picture, a dark one and a bright one. From such an edge the dark part is followed through
        // its triangles, and gets as much brighter as the edge says. What is as dark and no bridge's shadow: a tunnel's road (nothing but
        // roof round it), the ground under a hall (all of it under the roof), fields and asphalt of another colour (large, out of the
        // shade of GT4's sun, or not that much darker)
        struct Floor
        {
            Point p;
            uint32_t at, picture, light, part = 0; // light: its colours together; part: of which shadow, from 1
            float more[3]{};
        };
        std::vector<Floor> floor; // three a triangle
        been.clear();
        for (const Shape& s : shapes)
            if (s.blended)
                been.emplace(s.shape, uint8_t(1));
        std::unordered_map<uint32_t, uint8_t> placed;
        for (const Drawn& s : DrawnShapes(d))
            if (s.placed || !s.solid)
                placed.emplace(s.shape, uint8_t(1));
        for (const Shape& s : shapes)
            if (!placed.count(s.shape) && been.emplace(s.shape, uint8_t(1)).second)
                ShapePackets(d, s.shape, [&](const Packet& p) {
                    if (!p.colours || p.colourSize != 4)
                        return;
                    size_t from = 0;
                    for (const size_t n : p.strips)
                    {
                        for (size_t i = from; i + 2 < std::min(from + n, p.v.size()); i++)
                        {
                            const Point &a = p.v[i], &b = p.v[i + 1], &e = p.v[i + 2];
                            const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = e.x - a.x, vy = e.y - a.y, vz = e.z - a.z;
                            const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
                            if (!sane(a) || !sane(b) || !sane(e) || !(std::fabs(ny) > .7f * std::sqrt(nx * nx + ny * ny + nz * nz))) // (no wall: rock is as dark by itself)
                                continue;
                            for (size_t k = i; k < i + 3; k++)
                            {
                                const uint32_t at = uint32_t(p.colours + k * 4);
                                floor.push_back({ p.v[k], at, s.set << 4 ^ p.texture, uint32_t(d[at]) + d[at + 1] + d[at + 2] });
                            }
                        }
                        from += n;
                    }
                });
        const auto place = [](const Floor& f) { // (of one picture: the grass beside a road is darker than it)
            const auto part = [](float v) { return uint64_t(int64_t(std::floor(v * 10 + .5f))) & 0xFFFFF; };
            return (part(f.p.x) << 40 | part(f.p.z) << 20 | part(f.p.y)) * 0x9E3779B97F4A7C15ull ^ f.picture * 0xC2B2AE3D27D4EB4Full;
        };
        std::unordered_map<uint64_t, std::vector<uint32_t>> there;
        for (uint32_t i = 0; i < floor.size(); i++)
            there[place(floor[i])].push_back(i);
        struct Part
        {
            uint32_t all = 0, shaded = 0, deep = 0, roofed = 0;
            float area = 0;
            bool goes = false;
        };
        std::vector<Part> parts(1);
        std::vector<uint32_t> todo;
        for (const auto& [_, group] : there)
        {
            const Floor& bright = floor[*std::max_element(group.begin(), group.end(), [&](uint32_t a, uint32_t b) { return floor[a].light < floor[b].light; })];
            for (const uint32_t i : group)
                if (Floor& f = floor[i]; !f.part && f.light > 24 && f.light * 5 < bright.light * 2 && shaded(f.p))
                {
                    for (int a = 0; a < 3; a++)
                        f.more[a] = float(d[bright.at + a]) / std::max<int>(d[f.at + a], 1);
                    f.part = uint32_t(parts.size());
                    todo.push_back(i);
                    for (size_t next = todo.size() - 1; next < todo.size(); next++)
                    {
                        const Floor from = floor[todo[next]];
                        const auto spread = [&](uint32_t k) {
                            if (Floor& to = floor[k]; !to.part && to.light * 4 < from.light * 5)
                                to.part = from.part, std::copy(from.more, from.more + 3, to.more), todo.push_back(k);
                        };
                        const uint32_t first = todo[next] / 3 * 3;
                        for (uint32_t k = first; k < first + 3; k++)
                            spread(k);
                        for (const uint32_t k : there[place(from)])
                            spread(k);
                    }
                    parts.emplace_back();
                }
        }
        if (!todo.empty())
        {
            // the course from above: how high its highest is, two metres a place
            float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
            for (const uint32_t i : todo)
                u0 = std::min(u0, floor[i].p.x - 16), u1 = std::max(u1, floor[i].p.x + 16), v0 = std::min(v0, floor[i].p.z - 16), v1 = std::max(v1, floor[i].p.z + 16);
            const float cell = std::max({ 2.f, (u1 - u0) / 2000, (v1 - v0) / 2000 });
            const int w = int((u1 - u0) / cell) + 1, h = int((v1 - v0) / cell) + 1;
            std::vector<float> top(size_t(w) * h, -1e9f);
            for (const Triangle& t : solid)
            {
                const Point &a = t.p[0], &b = t.p[1], &e = t.p[2];
                const float turn = (b.z - e.z) * (a.x - e.x) + (e.x - b.x) * (a.z - e.z);
                if (std::fabs(turn) < 1e-4f)
                    continue;
                const int x0 = std::max(int(std::ceil((std::min({ a.x, b.x, e.x }) - u0) / cell - .5f)), 0), x1 = std::min(int(std::floor((std::max({ a.x, b.x, e.x }) - u0) / cell - .5f)), w - 1);
                const int z0 = std::max(int(std::ceil((std::min({ a.z, b.z, e.z }) - v0) / cell - .5f)), 0), z1 = std::min(int(std::floor((std::max({ a.z, b.z, e.z }) - v0) / cell - .5f)), h - 1);
                for (int z = z0; z <= z1; z++)
                    for (int x = x0; x <= x1; x++)
                    {
                        const float gx = u0 + (x + .5f) * cell - e.x, gz = v0 + (z + .5f) * cell - e.z, u = ((b.z - e.z) * gx + (e.x - b.x) * gz) / turn, v = ((e.z - a.z) * gx + (a.x - e.x) * gz) / turn;
                        if (u >= 0 && v >= 0 && u + v <= 1)
                            top[size_t(z) * w + x] = std::max(top[size_t(z) * w + x], u * a.y + v * b.y + (1 - u - v) * e.y);
                    }
            }
            const auto roof = [&](const Point& p) { // 1: one is over it; 2: and all round it
                int roofs = 0;
                for (int k = 0; k < 9; k++) // (the ninth is right over it)
                {
                    const float a = k * .7854f, r = k < 8 ? 13.f : 0.f;
                    const int x = int((p.x + r * std::cos(a) - u0) / cell), z = int((p.z + r * std::sin(a) - v0) / cell);
                    const bool over = x >= 0 && z >= 0 && x < w && z < h && top[size_t(z) * w + x] > p.y + 2.5f;
                    roofs += over;
                    if (k == 8)
                        return over ? roofs == 9 ? 2 : 1 : 0;
                }
                return 0;
            };
            for (const uint32_t i : todo)
            {
                Part& part = parts[floor[i].part];
                const Point &a = floor[i / 3 * 3].p, &b = floor[i / 3 * 3 + 1].p, &e = floor[i / 3 * 3 + 2].p;
                const int over = roof({ (a.x + b.x + e.x) / 3, a.y, (a.z + b.z + e.z) / 3 });
                part.all++, part.shaded += shaded(floor[i].p), part.deep += over == 2, part.roofed += over > 0;
                part.area += std::fabs((b.x - a.x) * (e.z - a.z) - (b.z - a.z) * (e.x - a.x)) / 6;
            }
            // (one shadow is several parts, a picture each: one that touches another that goes needs no roof of its own)
            const auto spot = [](const Point& p) { return std::array<int, 3>{ int(std::floor(p.x * 2)), int(std::floor(p.y * 2)), int(std::floor(p.z * 2)) }; };
            std::map<std::array<int, 3>, uint8_t> gone;
            for (bool more = true, first = true; more; first = false)
            {
                std::vector<uint8_t> next(parts.size());
                for (const uint32_t i : todo)
                    if (const Part& part = parts[floor[i].part]; !part.goes && part.shaded * 20 >= part.all * 19 && part.deep * 10 <= part.all && part.area < 1500)
                        next[floor[i].part] |= first ? part.roofed * 10 >= part.all && part.roofed * 10 <= part.all * 9 : gone.count(spot(floor[i].p)) > 0;
                more = false;
                for (const uint32_t i : todo)
                    if (next[floor[i].part])
                        parts[floor[i].part].goes = more = true, gone.emplace(spot(floor[i].p), uint8_t(1));
            }
            for (const uint32_t i : todo)
            {
                const Floor& f = floor[i];
                if (!parts[f.part].goes || !done.emplace(f.at, uint8_t(1)).second)
                    continue;
                std::array<uint8_t, 4> was{ d[f.at], d[f.at + 1], d[f.at + 2], d[f.at + 3] }, now = was;
                for (int a = 0; a < 3; a++)
                    now[a] = uint8_t(std::min(was[a] * f.more[a] + .5f, 255.f));
                if (now != was)
                    c.paint.push_back({ base + f.at, was, now }), c.paintedRoad++;
            }
        }
    }

    // --- the road's shine ---
    // GT4 lays it on through a model of the road (0x34 in the file), by its corners' alpha and its pictures'. That has holes where the
    // painted shadows are: they are filled from what is round them, and what is in the shade now is left out instead
    if (const uint32_t road = Read<uint32_t>(file, 0x34); c.scene && road && road < file.size() && file.size() - road > 0x70 && !memcmp(&file[road], "MDLS", 4) && file.size() - c.scene > 0xC20)
    {
        const std::span<const uint8_t> m = file.subspan(road);
        Pictures own{ m, {} };
        std::map<uint64_t, float> parts; // how much of each picture is there
        struct Part
        {
            Triangle t;
            float a[3];
        };
        std::vector<Part> all;
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        been.clear();
        for (const Shape& s : Shapes(m))
            if (s.blended && been.emplace(s.shape, uint8_t(1)).second)
                ShapePackets(m, s.shape, [&](const Packet& p) {
                    const auto [part, fresh] = parts.emplace(uint64_t(s.set) << 16 | p.texture, 1.0f);
                    if (std::array<uint8_t, size_t(Casters::kSide) * Casters::kSide> picture; fresh && s.set && own.Alpha(s.set, p.texture, picture.data()))
                    {
                        float sum = 0;
                        for (const uint8_t v : picture)
                            sum += v;
                        part->second = sum / (255 * picture.size());
                    }
                    const auto alpha = [&](size_t i) { return part->second * (p.colours && p.colourSize == 4 ? std::min(float(m[p.colours + i * 4 + 3]) / 128, 1.0f) : 1); };
                    size_t from = 0;
                    for (const size_t n : p.strips)
                    {
                        for (size_t i = from; i + 2 < std::min(from + n, p.v.size()); i++)
                            if (sane(p.v[i]) && sane(p.v[i + 1]) && sane(p.v[i + 2]))
                            {
                                all.push_back({ { { p.v[i], p.v[i + 1], p.v[i + 2] } }, { alpha(i), alpha(i + 1), alpha(i + 2) } });
                                for (const Point& q : all.back().t.p)
                                    x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), z0 = std::min(z0, q.z), z1 = std::max(z1, q.z);
                            }
                        from += n;
                    }
                });
        if (!all.empty())
        {
            const float cell = c.shineCell = std::max({ 1.5f, (x1 - x0) / 4000, (z1 - z0) / 4000 });
            c.shineX = x0 - 2 * cell, c.shineZ = z0 - 2 * cell, c.shineW = int((x1 - x0) / cell) + 5, c.shineH = int((z1 - z0) / cell) + 5;
            c.shineMap.assign(size_t(c.shineW) * c.shineH, 0);
            std::vector<uint8_t> is(c.shineMap.size()); // 1: the model is there, 2: a painted shadow
            const auto cover = [&](const Triangle& t, auto each) {
                float px[3], pz[3];
                for (int k = 0; k < 3; k++)
                    px[k] = (t.p[k].x - c.shineX) / cell, pz[k] = (t.p[k].z - c.shineZ) / cell;
                const float turn = (pz[1] - pz[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (pz[0] - pz[2]);
                if (std::fabs(turn) < 1e-6f)
                    return;
                for (int z = std::max(int(std::min({ pz[0], pz[1], pz[2] })), 0); z <= std::min(int(std::max({ pz[0], pz[1], pz[2] })), c.shineH - 1); z++)
                    for (int x = std::max(int(std::min({ px[0], px[1], px[2] })), 0); x <= std::min(int(std::max({ px[0], px[1], px[2] })), c.shineW - 1); x++)
                    {
                        const float gx = x + .5f - px[2], gz = z + .5f - pz[2], u = ((pz[1] - pz[2]) * gx + (px[2] - px[1]) * gz) / turn, v = ((pz[2] - pz[0]) * gx + (px[0] - px[2]) * gz) / turn;
                        if (u >= 0 && v >= 0 && u + v <= 1)
                            each(size_t(z) * c.shineW + x, u, v);
                    }
            };
            for (const Part& p : all)
                cover(p.t, [&](size_t at, float u, float v) {
                    is[at] |= 1;
                    c.shineMap[at] = std::max(c.shineMap[at], uint8_t(255 * (u * p.a[0] + v * p.a[1] + (1 - u - v) * p.a[2])));
                });
            for (const Triangle& t : shade)
                cover(t, [&](size_t at, float, float) { is[at] |= 2; });
            // the shadows, and the soft edge the holes have round them
            std::vector<size_t> open, still;
            const int w = c.shineW, h = c.shineH;
            for (int z = 2; z < h - 2; z++)
                for (int x = 2; x < w - 2; x++)
                {
                    bool near_ = false;
                    for (int k = 0; k < 25 && !near_; k++)
                        near_ = is[size_t(z + k / 5 - 2) * w + x + k % 5 - 2] & 2;
                    if (near_)
                        open.push_back(size_t(z) * w + x);
                }
            for (const size_t at : open)
                is[at] |= 4;
            for (int turn = 0; turn < 16 && !open.empty(); turn++, open.swap(still))
            {
                still.clear();
                std::vector<std::pair<size_t, uint8_t>> found;
                for (const size_t at : open)
                {
                    uint32_t sum = 0, n = 0;
                    for (int k = 0; k < 9; k++)
                        if (const size_t q = at + size_t(k / 3 - 1) * w + size_t(k % 3 - 1); (is[q] & 5) == 1 || (is[q] & 8))
                            sum += c.shineMap[q], n++;
                    if (n)
                        found.emplace_back(at, uint8_t(sum / n));
                    else
                        still.push_back(at);
                }
                for (const auto& [at, v] : found)
                    c.shineMap[at] = std::max(c.shineMap[at], v), is[at] |= 8;
            }
            // How bright, measured on all of GT4's courses against the course's own number for it. A course with a real mirror of
            // its scenery (Tsukuba in the wet, flag 0x10000) keeps GT4's, and so does one without a sun
            const uint32_t flags = Read<uint32_t>(file, c.scene + 0x10);
            for (int a = 0; a < 3 && (flags & 0xC00) && !(flags & 0x10000); a++)
                c.shine[a] = std::clamp(Read<float>(file, c.scene + 0xC10 + size_t(a) * 4), 0.0f, 1.0f) * std::clamp(.2f * Read<float>(file, c.scene + 0xC1C), .1f, .2f);
        }
    }

    // --- in pieces, so that only those round a place are drawn ---
    const auto pieces = [](const auto& corners, auto& all, std::vector<Casters::Piece>& to, bool far_) {
        using One = std::remove_cvref_t<decltype(corners[0])>;
        std::map<std::pair<int, int>, std::vector<One>> cells;
        const float wide = far_ ? Casters::kCell * 5 : Casters::kCell;
        for (size_t i = 0; i + 2 < corners.size(); i += 3)
        {
            const float x = (corners[i].x + corners[i + 1].x + corners[i + 2].x) / 3, z = (corners[i].z + corners[i + 1].z + corners[i + 2].z) / 3;
            auto& cell = cells[{ int(std::floor(x / wide)), int(std::floor(z / wide)) }];
            cell.insert(cell.end(), corners.begin() + ptrdiff_t(i), corners.begin() + ptrdiff_t(i + 3));
        }
        for (const auto& [place, cell] : cells)
        {
            Casters::Piece p{ { 1e9f, 1e9f, 1e9f }, { -1e9f, -1e9f, -1e9f }, uint32_t(all.size()), uint32_t(cell.size()), far_ };
            for (const One& k : cell)
                for (int a = 0; a < 3; a++)
                    p.low[a] = std::min(p.low[a], (&k.x)[a]), p.high[a] = std::max(p.high[a], (&k.x)[a]);
            all.insert(all.end(), cell.begin(), cell.end());
            to.push_back(p);
        }
    };
    std::vector<Point> corners;
    for (const Triangle& t : solid)
        corners.insert(corners.end(), t.p, t.p + 3);
    pieces(corners, c.solid, c.solidPieces, false), pieces(leaves, c.leaves, c.leafPieces, false);
    // --- what stands round the course (after the painted shadows are found: GT4 has made those without it) ---
    corners.clear(), leaves.clear();
    if (const std::span<const uint8_t> round_ = ModelsAt(file, 0x58); !round_.empty())
        Round(round_, c, corners, leaves);
    pieces(corners, c.solid, c.solidPieces, true), pieces(leaves, c.leaves, c.leafPieces, true);
    if (const std::span<const uint8_t> sky = ModelsAt(file, 0x54); !sky.empty())
        c.hills = HillsOf(sky);
    return c;
}
}
