#pragma once
// Lamps with a body. Some courses have street lamps that are a flat picture (Suzuka's, Capri's), or a tower whose floodlights are painted
// on a board (Autumn Ring's): they were never meant to shine or to be looked at. This makes a lamp of each: tubes, caps and
// glasses, laid out on the very picture it replaces, coloured with that picture and the light GT4 has given it. They are packets as the course's
// own (roofs.h, ShapePackets), so GT4 draws them as it does the rest of the course. What is on the disc stays as it is: the
// course's shapes are told to use them once the course is in memory (lamp_models.cpp).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <span>
#include <string_view>
#include <vector>

#include "hal/rygar/lamp_heads.h"

namespace hal::rygar
{
struct LampModels
{
    struct Part // a packet: one of the shape's own (old), or one of ours
    {
        int old = -1;
        uint32_t from = 0; // in packets
        uint16_t qwords = 0, texture = 0;
    };
    struct Shape
    {
        uint32_t number = 0; // in the course's set
        std::array<uint8_t, 16> was{}; // its first bytes, by which it is known in memory
        uint16_t corners = 0, triangles = 0;
        std::vector<Part> parts;
    };
    struct Glass // of a lamp
    {
        roofs::Point at{};
        uint32_t shape = 0;
        std::vector<LampPane> panes;
    };
    uint32_t scene = 0; // the course's light in its file: where the file is in memory is told by it
    int lamps = 0;
    std::vector<Shape> shapes;
    std::vector<uint8_t> packets; // whole quadwords each
    std::vector<Glass> glass;
};

namespace lamp_models
{
using namespace lamps;
inline Point operator+(const Point& a, const Point& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Point operator-(const Point& a, const Point& b) { return Less(a, b); }
inline Point operator*(const Point& a, float k) { return { a.x * k, a.y * k, a.z * k }; }
inline Point Cross(const Point& a, const Point& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline Point Unit(const Point& a)
{
    const float l = Length(a);
    return l > 1e-6f ? a * (1 / l) : Point{ 0, 1, 0 };
}

struct Vertex
{
    Point p, n;           // n: outwards
    float u = 0, v = 0;   // on the picture
    float light = 1;      // against the picture's own
};
struct Spot // of a picture: a part of it that is there, of the colour wanted
{
    float u, v;
};
struct Facet // a triangle of what the picture is on: the picture as that has it
{
    Point o, u, v; // where the picture's corner is, its sides (in metres)
    Spot c[3];
    float In(Spot s) const // 0 and more: in it; below: so far outside
    {
        const float turn = (c[1].v - c[2].v) * (c[0].u - c[2].u) + (c[2].u - c[1].u) * (c[0].v - c[2].v);
        const float a = ((c[1].v - c[2].v) * (s.u - c[2].u) + (c[2].u - c[1].u) * (s.v - c[2].v)) / turn, b = ((c[2].v - c[0].v) * (s.u - c[2].u) + (c[0].u - c[2].u) * (s.v - c[2].v)) / turn;
        return std::min({ a, b, 1 - a - b, 0.0f });
    }
};
// One lamp as it is made. The picture lies in the world as it did: u and v along it, w metres out of it
struct Lamp
{
    Point u, v, n;         // the picture's sides (in metres) where most of it is, and across it
    std::vector<Facet> facets; // (it is not as large everywhere on a twin lamp: each half has its own size)
    Point face;            // the side it is seen from
    Spot low, high;        // how much of the picture this is
    std::vector<std::vector<Vertex>> strips;
    std::vector<std::pair<Point, std::vector<LampPane>>> glass;

    Point At(float a, float b) const
    {
        const Facet& f = *std::max_element(facets.begin(), facets.end(), [&](const Facet& x, const Facet& y) { return x.In({ a, b }) < y.In({ a, b }); });
        return f.o + f.u * a + f.v * b;
    }
    // rows + 1 rings of columns + 1 corners
    void Skin(int rows, int columns, const std::function<Vertex(int, int)>& at)
    {
        for (int i = 0; i < rows; i++)
        {
            std::vector<Vertex> s;
            for (int k = 0; k <= columns; k++)
                s.push_back(at(i, k)), s.push_back(at(i + 1, k));
            const auto out = [&] { // (GT4 draws a triangle from where its corners go round this way)
                float sum = 0;
                for (size_t k = 0; k + 2 < s.size(); k++)
                    sum += Dot(Cross(s[k + 1].p - s[k].p, s[k + 2].p - s[k].p), s[k].n) * (k % 2 ? -1.0f : 1.0f);
                return sum;
            };
            if (out() < 0)
                for (size_t k = 0; k + 1 < s.size(); k += 2)
                    std::swap(s[k], s[k + 1]);
            strips.push_back(std::move(s));
        }
    }
    struct Ring
    {
        Point at;
        float radius;
    };
    // Round and hollow: a pole, an arm, a shade. The ways are across the picture unless it stands on it
    void Tube(const std::vector<Ring>& path, int sides, Spot on, float light = 1)
    {
        std::vector<std::array<Point, 2>> across;
        for (size_t i = 0; i < path.size(); i++)
        {
            const Point along = Unit(path[std::min(i + 1, path.size() - 1)].at - path[i ? i - 1 : 0].at), side = Unit(n - along * Dot(n, along));
            across.push_back({ side, Cross(along, side) });
        }
        Skin(int(path.size()) - 1, sides, [&](int i, int k) {
            const float a = 6.2831853f * float(k % sides) / float(sides);
            const Point way = across[size_t(i)][0] * std::cos(a) + across[size_t(i)][1] * std::sin(a);
            // (a shade opens downwards: its outside looks up)
            const size_t last = path.size() - 1, from = i ? size_t(i) - 1 : 0, to = std::min(size_t(i) + 1, last);
            const Point run = path[to].at - path[from].at;
            const float l = std::max(Length(run), 1e-4f), wider = path[to].radius - path[from].radius;
            return Vertex{ path[size_t(i)].at + way * path[size_t(i)].radius, Unit(way * l - Unit(run) * wider), on.u, on.v, light };
        });
    }
    // A part of an egg, from the pole at c + up on: from and to in half turns. shines: it is the lamp's glass
    void Egg(const Point& c, const Point& along, const Point& side, const Point& up, float from, float to, int rows, int sides, const std::function<Spot(const Point&)>& on, float light = 1, bool shines = false)
    {
        const auto at = [&](int i, int k) {
            const float t = 3.14159265f * (from + (to - from) * float(i) / float(rows)), a = 6.2831853f * float(k % sides) / float(sides);
            const float x = std::cos(a) * std::sin(t), y = std::sin(a) * std::sin(t), z = std::cos(t);
            const Point way = along * x + side * y + up * z;
            const Spot s = on({ x, y, z });
            return Vertex{ c + way, Unit(along * (x / Dot(along, along)) + side * (y / Dot(side, side)) + up * (z / Dot(up, up))), s.u, s.v, light };
        };
        Skin(rows, sides, at);
        if (!shines)
            return;
        glass.push_back({ c + up * std::cos(3.14159265f * (from + to) / 2), {} });
        for (int i = 0; i < rows; i++)
            for (int k = 0; k < sides; k++)
                for (int half = 0; half < 2; half++)
                {
                    const int ways[2][3][2] = { { { 0, 0 }, { 1, 0 }, { 0, 1 } }, { { 1, 0 }, { 1, 1 }, { 0, 1 } } };
                    LampPane p{ {}, 0, 0, false, true, true };
                    Point out{};
                    for (int j = 0; j < 3; j++)
                    {
                        const Vertex q = at(i + ways[half][j][0], k + ways[half][j][1]);
                        // (white over most of it: its edge has a little of its colour)
                        const float edge = from > 0 ? 1 - float(i + ways[half][j][0]) / float(rows) : 0; // (a ball has none)
                        p.c[j] = { q.p + q.n * .004f, edge * .8f, 0 }, out = out + q.n;
                    }
                    const Point turn = Cross(p.c[1].p - p.c[0].p, p.c[2].p - p.c[0].p);
                    if (Length(turn) < 1e-9f)
                        continue;
                    if (Dot(turn, out) > 0) // (GlassPS's side)
                        std::swap(p.c[1], p.c[2]);
                    glass.back().second.push_back(p);
                }
    }
};

// A street lamp: an arm along the picture, from its mast to the head, and the head at the end of it, its glass below
struct Street
{
    std::array<Spot, 6> arm; // from the mast
    Spot tip, neck;          // the head's ends
    float radius;            // the arm's, at the mast
    Spot metal;              // on the picture
};
inline void MakeStreet(Lamp& l, const Street& s)
{
    std::vector<Lamp::Ring> path;
    for (size_t i = 0; i < s.arm.size(); i++)
        path.push_back({ l.At(s.arm[i].u, s.arm[i].v), s.radius * (1 - .06f * float(i)) });
    const Point tip = l.At(s.tip.u, s.tip.v), neck = l.At(s.neck.u, s.neck.v), along = Unit(tip - neck), side = l.n, up = Unit(Cross(along, side).y < 0 ? Cross(side, along) : Cross(along, side));
    path.push_back({ neck + along * .06f, s.radius * .8f });
    l.Tube(path, 6, s.metal, .8f);
    const float length = Length(tip - neck);
    const Point middle = neck + along * (length * .52f);
    const auto metal = [&](const Point&) { return s.metal; };
    // the neck goes over into the housing, which is flat below; the glass hangs out of it
    l.Tube({ { neck - along * .04f, s.radius * .9f }, { neck + along * .05f, s.radius * 1.25f }, { neck + along * (length * .3f), length * .13f } }, 8, s.metal, .9f);
    l.Egg(middle, along * (length * .5f), side * (length * .29f), up * (length * .2f), 0, .5f, 3, 10, metal);
    l.Egg(middle, along * (length * .5f), side * (length * .29f), up * (length * .07f), .5f, .82f, 2, 10, metal, .75f);
    l.Egg(middle + along * (length * .04f) - up * (length * .035f), along * (length * .37f), side * (length * .215f), up * (length * .15f), .5f, 1, 3, 10, metal, .6f, true);
}
// A ball of glass, painted with the ball on the picture, and what holds it: from below, or an arm from above
struct Ball
{
    Spot at, half; // on the picture: its middle, and how far it goes from there
    float radius;  // in metres
    Spot metal;
};
inline void MakeBall(Lamp& l, const Ball& b, bool hangs)
{
    const Point c = l.At(b.at.u, b.at.v), along = Unit(l.u), up = Unit(l.v) * -1.0f;
    const auto painted = [&](const Point& p) { return Spot{ b.at.u + p.x * b.half.u * .8f, b.at.v - p.z * b.half.v * .8f }; };
    l.Egg(c, along * b.radius, l.n * b.radius, up * b.radius, 0, 1, 8, 12, painted, 1, true);
    const float way = hangs ? 1.0f : -1.0f, r = b.radius;
    std::vector<Lamp::Ring> cap{ { c + up * (way * r * .72f), r * .72f }, { c + up * (way * r * 1.02f), r * .5f }, { c + up * (way * r * 1.5f), r * .2f } };
    if (!hangs)
        cap.push_back({ c + up * (way * r * 2.4f), r * .2f });
    l.Tube(cap, 8, b.metal, hangs ? 1.2f : 2);
}
// Two of them on a mast
inline void MakePair(Lamp& l)
{
    const Spot metal{ .11f, .63f };
    for (const bool right : { false, true })
    {
        const auto u = [&](float a) { return right ? 1.004f - a : a; };
        MakeBall(l, { { u(.107f), .845f }, { .095f, .14f }, .225f, metal }, true);
        std::vector<Lamp::Ring> arm;
        for (const Spot& s : { Spot{ .47f, .66f }, { .455f, .58f }, { .45f, .45f }, { .43f, .34f }, { .38f, .265f }, { .29f, .225f }, { .21f, .25f }, { .15f, .32f }, { .117f, .42f }, { .107f, .62f } })
            arm.push_back({ l.At(u(s.u), s.v), .018f });
        l.Tube(arm, 5, metal);
    }
    l.Tube({ { l.At(.502f, 1.02f), .05f }, { l.At(.502f, .55f), .045f }, { l.At(.502f, .16f), .028f }, { l.At(.502f, .12f), .045f }, { l.At(.502f, .02f), .006f } }, 6, metal);
}
// A shade on an iron bracket (its picture lies on its side: u goes down, v towards the mast)
inline void MakeBracket(Lamp& l)
{
    const Spot metal{ .195f, .35f }, clear{ .62f, .15f };
    const auto line = [&](std::initializer_list<Spot> path, float radius) {
        std::vector<Lamp::Ring> rings;
        for (const Spot& s : path)
            rings.push_back({ l.At(s.u, s.v), radius });
        l.Tube(rings, 5, metal, 1.5f);
    };
    line({ { .195f, 1.03f }, { .195f, .13f } }, .017f);
    line({ { .2f, .37f }, { .42f, .5f }, { .66f, .64f }, { .85f, .76f }, { .93f, .84f }, { .9f, .92f }, { .78f, .97f }, { .6f, .985f }, { .42f, .96f }, { .3f, .9f }, { .27f, .85f }, { .35f, .8f }, { .5f, .79f }, { .6f, .83f }, { .58f, .88f }, { .48f, .895f } }, .009f);
    line({ { .22f, .46f }, { .3f, .36f }, { .45f, .32f }, { .56f, .335f }, { .61f, .38f }, { .57f, .42f }, { .47f, .425f }, { .44f, .39f } }, .008f);
    const auto down = [&](float u, float radius) { return Lamp::Ring{ l.At(u, .15f), radius }; };
    l.Tube({ down(.05f, .004f), down(.13f, .02f), down(.2f, .024f), down(.3f, .022f), down(.36f, .05f), down(.45f, .075f), down(.52f, .16f), down(.555f, .175f) }, 10, metal, 1.6f);
    l.Tube({ down(.555f, .175f), down(.5f, .1f) }, 10, metal, 1.2f); // (its inside)
    l.Egg(l.At(.53f, .15f), Unit(l.v) * .1f, l.n * .1f, Unit(l.u) * -.11f, .5f, 1, 4, 10, [&](const Point&) { return clear; }, 1.6f, true);
}
// The floodlights painted on a board, before it: the part of the board that is one plane
inline void MakeFloodlights(Lamp& l)
{
    const Spot metal{ .5f, .965f }, bright{ .21f, .85f };
    const Point down = Unit(l.v), look = Unit(l.face + down * .4f), side = Unit(l.u - look * Dot(l.u, look)), across = Cross(look, side);
    for (const float u : { .205f, .438f, .645f })
        for (const float v : { .165f, .375f, .53f, .68f, .845f })
            if (u >= l.low.u && u < l.high.u)
            {
                const Point at = l.At(u, v), c = at + look * .34f;
                l.Tube({ { at - look * .05f, .09f }, { at + look * .1f, .13f }, { at + look * .22f, .22f }, { c, .245f } }, 10, metal, 1.5f);
                l.Egg(c - look * .02f, side * .235f, across * .235f, look * -.07f, .5f, 1, 2, 10, [&](const Point&) { return bright; }, 1.2f, true);
            }
}

struct Kind
{
    uint32_t picture;
    float apart;   // metres: what is no further from another part of it is the same lamp's; 0: each plane of it is one
    bool stays;    // the picture stays, with the lamps before it
    void (*make)(Lamp&);
};
inline constexpr auto kOnMast = [](Lamp& l) { MakeBall(l, { { .5f, .27f }, { .46f, .24f }, .205f, { .5f, .75f } }, false); };
inline constexpr Kind kKinds[] = {
    // Suzuka: beside the road, and on the poles of the power line
    { 0x67F5EC51u, .5f, false, [](Lamp& l) { MakeStreet(l, { { { { .955f, 1.0f }, { .93f, .82f }, { .87f, .66f }, { .74f, .47f }, { .55f, .31f }, { .33f, .19f } } }, { .025f, .115f }, { .215f, .15f }, .034f, { .125f, .085f } }); } },
    { 0x38EE7991u, .5f, false, [](Lamp& l) { MakeStreet(l, { { { { .985f, 1.0f }, { .985f, .7f }, { .955f, .6f }, { .88f, .52f }, { .62f, .345f }, { .4f, .22f } } }, { .02f, .11f }, { .27f, .165f }, .03f, { .14f, .08f } }); } },
    // Capri, and Capri the other way round
    { 0x85C7141Du, .4f, false, kOnMast }, { 0x1C32731Du, .4f, false, kOnMast },
    { 0xAC18EBC3u, 2, false, MakePair }, { 0x94F3EBC3u, 2, false, MakePair },
    { 0x3EB01BBAu, .5f, false, MakeBracket }, { 0xFD9100BAu, .5f, false, MakeBracket },
    // Autumn Ring's towers
    { 0x3C70529Fu, 0, true, MakeFloodlights },
};
inline const Kind* KindOf(uint32_t picture)
{
    const auto* k = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const Kind& a) { return a.picture == picture; });
    return k == std::end(kKinds) ? nullptr : k;
}

// Packets of strips: what VIF1 unpacks for VU1, as the course's own have it (ShapePackets reads them)
inline void Pack(const std::vector<std::vector<Vertex>>& strips, const std::function<uint32_t(const Vertex&)>& colour, float scale, uint16_t texture, LampModels& to, LampModels::Shape& shape)
{
    constexpr size_t kMost = 60; // (there is room for 64 corners)
    for (size_t i = 0; i < strips.size();)
    {
        size_t n = strips[i].size(), k = i + 1;
        while (k < strips.size() && n + strips[k].size() <= kMost && k - i < 16)
            n += strips[k++].size();
        std::vector<uint8_t> d;
        const auto word = [&](uint32_t w) { d.insert(d.end(), reinterpret_cast<const uint8_t*>(&w), reinterpret_cast<const uint8_t*>(&w) + 4); };
        const auto each = [&](auto&& f) {
            for (size_t s = i; s < k; s++)
                for (const Vertex& v : strips[s])
                    f(v);
        };
        const uint32_t count = uint32_t(n) << 16;
        for (const uint32_t w : { 0x6801C0C0u, 0x8000u | uint32_t(n), 0x303E4000u, 0x00001412u, 0x05000000u, 0x68008000u | count })
            word(w);
        each([&](const Vertex& v) { for (const float a : { v.p.x, v.p.y, v.p.z }) word(uint32_t(int32_t(std::lround(a / scale)))); });
        word(0x6E00C080u | count);
        each([&](const Vertex& v) { word(colour(v)); });
        word(0x65008040u | count);
        each([&](const Vertex& v) { word(uint32_t(uint16_t(int16_t(std::lround(v.u * 4096)))) | uint32_t(uint16_t(int16_t(std::lround(v.v * 4096)))) << 16); });
        word(0x20000000u), word(0x3F3F3F3Fu);
        std::vector<uint8_t> list{ uint8_t(k - i) };
        for (size_t s = i; s < k; s++)
            list.push_back(uint8_t((strips[s].size() - 2) * 3)), shape.triangles += uint16_t(strips[s].size() - 2);
        word(0x7200C040u | uint32_t(list.size()) << 16);
        list.resize((list.size() + 3) & ~size_t(3));
        d.insert(d.end(), list.begin(), list.end());
        d.resize((d.size() + 15) & ~size_t(15));
        shape.parts.push_back({ -1, uint32_t(to.packets.size()), uint16_t(d.size() / 16), texture });
        shape.corners += uint16_t(n);
        to.packets.insert(to.packets.end(), d.begin(), d.end());
        i = k;
    }
}
}

inline std::vector<uint32_t> LampPicturesGone() // that lamps with a body stand for
{
    std::vector<uint32_t> out;
    for (const lamp_models::Kind& k : lamp_models::kKinds)
        if (!k.stays)
            out.push_back(k.picture);
    return out;
}
inline constexpr const char* kFlatLampCourses[] = { "suzuka", "capri", "autumn" }; // (parts of the names of those that have a kKinds)
const LampModels* LampsWithBody(); // the course's of the scene that is set up; null: it keeps its own (lamp_models.cpp)

// A course whose lamps are pictures; file: the course's
inline LampModels MakeLampModels(std::span<const uint8_t> file)
{
    using namespace lamp_models;
    LampModels out;
    const std::span<const uint8_t> d = CourseModels(file);
    float sun[3];
    casters::Sun(file, sun, out.scene);
    if (d.empty() || !out.scene)
        return out;
    std::map<uint32_t, uint32_t> sets;
    for (const casters::Shape& s : casters::Shapes(d))
        sets.emplace(s.shape, s.set);
    casters::Pictures pictures{ d, {} };
    std::map<uint64_t, uint32_t> checks;
    std::map<uint32_t, bool> been;
    for (const Drawn& s : DrawnShapes(d))
    {
        const uint32_t set = sets[s.shape];
        if (s.placed || !set || !been.try_emplace(s.shape).second)
            continue;
        const float scale = Read<float>(d, s.shape + 4);
        if (!(scale > 0) || Read<uint8_t>(d, s.shape + 9) != 0x40) // (what these packets are is known: ShapePackets)
            continue;
        LampModels::Shape shape;
        shape.number = s.number;
        memcpy(shape.was.data(), &d[s.shape], shape.was.size());
        bool ours = false;
        int number = -1;
        ShapePackets(d, s.shape, [&](const Packet& p) {
            number++;
            const auto [check, fresh] = checks.try_emplace(uint64_t(set) << 9 | (p.texture & 0x1FF), 0u);
            if (fresh)
                check->second = pictures.Check(set, p.texture);
            const Kind* kind = KindOf(check->second);
            const bool known = kind && p.uv && p.uvWhole && p.colours && p.colourSize == 4;
            if (!known || kind->stays)
                shape.parts.push_back({ number, 0, 0, 0 });
            if (!known)
                return;
            // its triangles, and which of them are one lamp's
            struct Triangle
            {
                size_t c[3];
                Point middle, normal;
                float on; // how much of the picture it has
            };
            std::vector<Triangle> all;
            const auto uv = [&](size_t i) { return Spot{ float(Read<int16_t>(d, p.uv + i * 4)) / 4096, float(Read<int16_t>(d, p.uv + i * 4 + 2)) / 4096 }; };
            size_t from = 0;
            for (const size_t corners : p.strips)
            {
                for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                {
                    const Point a = p.v[i], b = p.v[i + 1], c = p.v[i + 2], n = Cross(b - a, c - a);
                    const Spot x = uv(i), y = uv(i + 1), z = uv(i + 2);
                    all.push_back({ { i, i + 1, i + 2 }, (a + b + c) * (1 / 3.0f), Unit(n) * ((i - from) % 2 ? -1.0f : 1.0f), std::fabs((y.u - x.u) * (z.v - x.v) - (y.v - x.v) * (z.u - x.u)) });
                }
                from += corners;
            }
            Groups groups(all.size());
            for (size_t i = 0; i < all.size(); i++)
                for (size_t k = i + 1; k < all.size(); k++)
                    if (kind->apart > 0 || Dot(all[i].normal, all[k].normal) > .99f)
                    for (const size_t a : all[i].c)
                        for (const size_t b : all[k].c)
                            if (Length(p.v[a] - p.v[b]) < .02f || Length(all[i].middle - all[k].middle) < kind->apart) // (apart 0: never)
                                groups.Join(i, k);
            std::vector<std::vector<Vertex>> strips;
            std::vector<uint32_t> colours; // of each strip's lamp: light to each side of it, two each
            std::map<size_t, std::vector<size_t>> found;
            for (size_t i = 0; i < all.size(); i++)
                found[groups.Of(i)].push_back(i);
            for (const auto& [first, own] : found)
            {
                // where the picture lies, by the triangle that has most of it
                const Triangle& t = all[*std::max_element(own.begin(), own.end(), [&](size_t a, size_t b) { return all[a].on < all[b].on; })];
                if (t.on < 1e-5f)
                    continue;
                const auto facet = [&](const Triangle& q) {
                    const Spot x = uv(q.c[0]), y = uv(q.c[1]), z = uv(q.c[2]);
                    const Point a = p.v[q.c[0]], b = p.v[q.c[1]] - a, c = p.v[q.c[2]] - a;
                    const float turn = 1 / ((y.u - x.u) * (z.v - x.v) - (y.v - x.v) * (z.u - x.u));
                    const Point u = (b * (z.v - x.v) - c * (y.v - x.v)) * turn, v = (c * (y.u - x.u) - b * (z.u - x.u)) * turn;
                    return Facet{ a - u * x.u - v * x.v, u, v, { x, y, z } };
                };
                Lamp l;
                const Facet main = facet(t);
                l.u = main.u, l.v = main.v, l.n = Unit(Cross(l.u, l.v)), l.face = t.normal;
                for (const size_t i : own) // (not the one across it, which many have)
                    if (all[i].on > 1e-5f && std::fabs(Dot(all[i].normal, l.n)) > .9f)
                        l.facets.push_back(facet(all[i]));
                l.low = { 1e9f, 1e9f }, l.high = { -1e9f, -1e9f };
                for (const size_t i : own)
                    for (const size_t k : all[i].c)
                        l.low = { std::min(l.low.u, uv(k).u), std::min(l.low.v, uv(k).v) }, l.high = { std::max(l.high.u, uv(k).u), std::max(l.high.v, uv(k).v) };
                kind->make(l);
                // the light GT4 has given the picture, on each of its sides
                std::array<float, 3> side[2]{};
                int count[2]{};
                for (const size_t i : own)
                    for (const size_t k : all[i].c)
                    {
                        const int which = Dot(all[i].normal, l.n) > 0;
                        for (int j = 0; j < 3; j++)
                            side[which][size_t(j)] += float(d[p.colours + k * 4 + size_t(j)]);
                        count[which]++;
                    }
                for (int w = 0; w < 2; w++)
                    for (float& j : side[w])
                        j /= float(std::max(count[w], 1));
                for (int w = 0; w < 2; w++)
                    if (!count[w])
                        side[w] = side[!w];
                for (std::vector<Vertex>& strip : l.strips)
                {
                    strips.push_back(std::move(strip));
                    for (int w = 0; w < 2; w++)
                        colours.push_back(uint32_t(side[w][0]) | uint32_t(side[w][1]) << 8 | uint32_t(side[w][2]) << 16);
                }
                // (each corner's colour goes with it: by its side of the picture, and more from above)
                for (size_t i = strips.size() - l.strips.size(); i < strips.size(); i++)
                    for (Vertex& v : strips[i])
                        v.n = { Dot(v.n, l.n), v.n.y, float(i) };
                for (auto& [at, panes] : l.glass)
                {
                    for (LampPane& q : panes)
                        q.shape = s.number, q.model = s.model;
                    out.glass.push_back({ at, s.number, std::move(panes) });
                }
                out.lamps += int(l.glass.size());
            }
            ours = ours || !strips.empty();
            Pack(strips, [&](const Vertex& v) {
                    const size_t i = size_t(v.n.z);
                    const float to = std::clamp(.5f + v.n.x * .5f, 0.0f, 1.0f), light = v.light * (.92f + .14f * v.n.y);
                    uint32_t c = 0x80000000u;
                    for (int j = 0; j < 24; j += 8)
                        c |= uint32_t(std::clamp((float(colours[i * 2] >> j & 255) * (1 - to) + float(colours[i * 2 + 1] >> j & 255) * to) * light, 0.0f, 255.0f)) << j;
                    return c;
                }, scale, p.texture, out, shape);
        });
        if (ours && number + 1 == int(Read<uint16_t>(d, s.shape + 10)))
            out.shapes.push_back(std::move(shape));
    }
    return out;
}

// The lamps that have a body now shine from the glass of that
inline void GlassOf(const LampModels& m, CourseLights& lights)
{
    using namespace lamp_models;
    for (LampHead& h : lights.heads)
    {
        const uint32_t shape = h.panes ? lights.glass[h.glass].shape : ~0u;
        const LampModels::Glass* own = nullptr;
        float best = .8f;
        for (const LampModels::Glass& g : m.glass)
            if (const float away = Length(g.at - h.at); g.shape == shape && away < best)
                best = away, own = &g;
        if (!own)
            continue;
        h.at = own->at, h.glass = uint32_t(lights.glass.size()), h.panes = uint32_t(own->panes.size());
        lights.glass.insert(lights.glass.end(), own->panes.begin(), own->panes.end());
    }
}
}
