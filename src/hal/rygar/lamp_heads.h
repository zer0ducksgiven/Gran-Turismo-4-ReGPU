#pragma once
// Where the lamps of the lights beside a track are. The author's list (light_data.h) has a light for what lights the road: one for all
// the lamps of a rig, before or between them, or somewhere on the mast, and now and then on a loudspeaker. What is seen to shine must be
// the lamps themselves, so they are looked for in the course as it is drawn: by the pictures they are drawn with.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "hal/rygar/casters.h"
#include "hal/rygar/street_lamps.h"

namespace hal::rygar
{
// A lamp on a picture (casters::Pictures::Check): a point of it (u1 0), or a part of it, whose triangles that hang together are one lamp
struct LampPicture
{
    uint32_t picture;
    float u, v, u1 = 0, v1 = 0;
};
inline constexpr LampPicture kLampPictures[] = {
    // a lens that has a picture for itself
    { 0x767281A7u, .5f, .5f }, { 0x01C702A5u, .5f, .5f }, { 0x1ABD6A4Fu, .5f, .5f }, { 0xD28A2106u, .5f, .5f }, { 0xBA81B353u, .5f, .5f }, { 0xD0475DB6u, .5f, .5f }, // apricot, icerace; autumn, mini; deepforest; grandvalley; highspeedring
    { 0xEA2C7479u, .5f, .5f }, { 0xA4BE1FCEu, .5f, .5f }, { 0xF29541D1u, .5f, .5f }, { 0x2E11E84Bu, .5f, .5f }, { 0xDECCA224u, .5f, .5f }, { 0xAECA70BDu, .5f, .5f }, { 0xC210D43Bu, .5f, .5f }, // gymkhana, gymkhana_super; 20r60r; grandcanyon; new_fisco; motegi
    { 0xFCDFB3B6u, .5f, .5f }, { 0x4B935FDEu, .5f, .5f }, { 0x9640384Cu, .5f, .5f }, { 0xC4809432u, .5f, .5f }, { 0x2E86AA49u, .5f, .5f }, { 0xECCC1209u, .5f, .5f }, // testcourse; smtsouth; seattle; trialmt
    { 0x9EFC3685u, .5f, .45f }, { 0x12F9334Au, .5f, .6f }, { 0xD66C6797u, .45f, .55f }, { 0x68E2E592u, .5f, .6f }, // icerace; ss_rialt
    // one beside other things
    { 0x9CC60587u, .37f, .25f }, { 0x513EAB44u, .37f, .27f }, { 0x46CA74FEu, .37f, .27f }, { 0x0AF184D6u, .5f, .25f }, { 0x74E57753u, .5f, .25f }, { 0x2402158Cu, .77f, .5f }, // testcourse; tsukuba, tsukuba_wet; midfield; new_fisco
    { 0x78ADFDBEu, .25f, .67f }, { 0x78ADFDBEu, .87f, .82f }, { 0x78ADFDBEu, .87f, .5f }, { 0xA4D11E05u, .78f, .47f }, { 0x330C4BABu, .78f, .47f }, // sarthe; kashiwa
    { 0xFD1E24B6u, .25f, .5f }, { 0xFD1E24B6u, .75f, .5f }, { 0x9E1D3E16u, .25f, .5f }, { 0x9E1D3E16u, .75f, .5f }, { 0x12F5012Cu, .25f, .5f }, { 0x12F5012Cu, .75f, .5f }, // new_fisco; oval; motegi
    // many painted on one: the row on sarthe's building, infineon's three boards, autumn's tower, the round towers of motegi and the oval (every other row)
    { 0x63FEFC29u, .1f, .5f }, { 0x63FEFC29u, .3f, .5f }, { 0x63FEFC29u, .5f, .5f }, { 0x63FEFC29u, .7f, .5f }, { 0x63FEFC29u, .9f, .5f },
    { 0xF3D5E930u, .08f, .22f }, { 0xF3D5E930u, .28f, .22f }, { 0xF3D5E930u, .5f, .22f }, { 0xF3D5E930u, .72f, .22f }, { 0xF3D5E930u, .92f, .22f },
    { 0xF3D5E930u, .08f, .74f }, { 0xF3D5E930u, .28f, .74f }, { 0xF3D5E930u, .5f, .74f }, { 0xF3D5E930u, .72f, .74f }, { 0xF3D5E930u, .92f, .74f },
    { 0x541757C2u, .14f, .17f }, { 0x541757C2u, .38f, .17f }, { 0x541757C2u, .65f, .17f }, { 0x541757C2u, .9f, .17f }, { 0x541757C2u, .14f, .52f }, { 0x541757C2u, .38f, .52f }, { 0x541757C2u, .65f, .52f }, { 0x541757C2u, .9f, .52f },
    { 0xAF14580Au, .095f, .2f }, { 0xAF14580Au, .2f, .2f }, { 0xAF14580Au, .28f, .2f }, { 0xAF14580Au, .385f, .2f }, { 0xAF14580Au, .595f, .2f }, { 0xAF14580Au, .7f, .2f }, { 0xAF14580Au, .78f, .2f }, { 0xAF14580Au, .885f, .2f },
    { 0xAF14580Au, .095f, .7f }, { 0xAF14580Au, .2f, .7f }, { 0xAF14580Au, .28f, .7f }, { 0xAF14580Au, .385f, .7f }, { 0xAF14580Au, .595f, .7f }, { 0xAF14580Au, .7f, .7f }, { 0xAF14580Au, .78f, .7f }, { 0xAF14580Au, .885f, .7f },
    { 0x3C70529Fu, .3f, .2f }, { 0x3C70529Fu, .5f, .2f }, { 0x3C70529Fu, .72f, .2f }, { 0x3C70529Fu, .3f, .45f }, { 0x3C70529Fu, .5f, .45f }, { 0x3C70529Fu, .72f, .45f },
    { 0x3C70529Fu, .3f, .7f }, { 0x3C70529Fu, .5f, .7f }, { 0x3C70529Fu, .72f, .7f }, { 0x3C70529Fu, .3f, .87f }, { 0x3C70529Fu, .5f, .87f }, { 0x3C70529Fu, .72f, .87f },
    { 0x251D6359u, .25f, .13f }, { 0x251D6359u, .72f, .13f }, { 0x251D6359u, .25f, .6f }, { 0x251D6359u, .72f, .6f }, { 0x517B4E6Bu, .25f, .13f }, { 0x517B4E6Bu, .72f, .13f }, { 0x517B4E6Bu, .25f, .6f }, { 0x517B4E6Bu, .72f, .6f },
    { 0xEA7B8E41u, .25f, .13f }, { 0xEA7B8E41u, .72f, .13f }, { 0xEA7B8E41u, .25f, .6f }, { 0xEA7B8E41u, .72f, .6f },
    // heads and glasses that are a body: tsukuba's and the old fisco's street lamps, seattle's globes, paris_tarmac's lanterns, infineon's floodlights, kashiwa's street lamps
    { 0x513EAB44u, -.01f, .5f, .26f, .86f }, { 0x46CA74FEu, -.01f, .5f, .26f, .86f }, { 0x299067D6u, -9, -9, 9, 9 }, { 0x59E5F4CEu, -9, -9, 9, 9 },
    { 0xAE4A8E5Du, -.01f, .49f, .51f, 1.01f }, { 0xB251A387u, .76f, .49f, 1.01f, 1.01f }, { 0x1E7ED836u, -.01f, .05f, .46f, 1.01f }, { 0xA4D11E05u, .85f, .12f, .9f, .15f }, { 0x330C4BABu, .85f, .12f, .9f, .15f },
};
struct LampHead
{
    roofs::Point at, face; // face: the way its glass looks or the opposite one, length 1; 0: every way (a globe)
};
struct CourseLight
{
    TrackLight light;
    int first = 0, count = 0; // its lamps in CourseLights::heads; the way they look is the light's side by now
    bool shines = true;       // without lamps of its own: where it is, something shines (else the lamps there are others')
};
struct CourseLights
{
    std::vector<CourseLight> lights;
    std::vector<LampHead> heads;
};

namespace lamps
{
using namespace roofs;
inline Point Less(const Point& a, const Point& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline float Dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(const Point& a) { return std::sqrt(Dot(a, a)); }
struct Found // what is one lamp: its corners' box, the sum of its triangles' normals
{
    Point low{ 1e9f, 1e9f, 1e9f }, high{ -1e9f, -1e9f, -1e9f }, normal{};
    int n = 0;
    void Add(const Point& p)
    {
        low = { std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z) }, high = { std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z) };
    }
    void Turn(const Point& a) { normal = { normal.x + a.x, normal.y + a.y, normal.z + a.z }, n++; }
    LampHead Head() const
    {
        const float l = Length(normal);
        const bool flat = l > n * .5f;
        return { { (low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2 }, flat ? Point{ normal.x / l, normal.y / l, normal.z / l } : Point{} };
    }
};
// Which of n things hang together: each one's first
struct Groups
{
    std::vector<size_t> to;
    explicit Groups(size_t n) : to(n) { std::iota(to.begin(), to.end(), size_t(0)); }
    size_t Of(size_t i)
    {
        while (to[i] != i)
            i = to[i] = to[to[i]];
        return i;
    }
    void Join(size_t a, size_t b) { a = Of(a), b = Of(b), to[std::max(a, b)] = std::min(a, b); }
};
struct Corner
{
    Point p;
    float u, v;
};
struct Piece // a triangle drawn with a lamp's picture
{
    uint32_t picture;
    Corner c[3];
    Point normal;
};

// The triangles of the course that are drawn with one of kLampPictures
inline std::vector<Piece> Pieces(std::span<const uint8_t> d)
{
    std::map<uint32_t, uint32_t> sets; // of each shape
    for (const casters::Shape& s : casters::Shapes(d))
        sets.emplace(s.shape, s.set);
    std::vector<Drawn> drawn = DrawnShapes(d);
    std::stable_sort(drawn.begin(), drawn.end(), [&](const Drawn& a, const Drawn& b) { return sets[a.shape] < sets[b.shape]; }); // (one set is unpacked at a time)
    casters::Pictures pictures{ d, {} };
    std::unordered_map<uint64_t, uint32_t> checks;
    std::vector<Piece> out;
    for (const Drawn& s : drawn)
        if (const uint32_t set = sets[s.shape])
            ShapePackets(d, s.shape, [&](const Packet& p) {
                if (!p.uv)
                    return;
                const auto [check, fresh] = checks.try_emplace(uint64_t(set) << 9 | (p.texture & 0x1FF), 0u);
                if (fresh)
                {
                    const uint32_t c = pictures.Check(set, p.texture);
                    check->second = std::any_of(std::begin(kLampPictures), std::end(kLampPictures), [&](const LampPicture& l) { return l.picture == c; }) ? c : 0;
                }
                if (!check->second)
                    return;
                const auto corner = [&](size_t i) {
                    const Point at = s.placed ? s.at.At(p.v[i]) : p.v[i];
                    return p.uvWhole ? Corner{ at, float(Read<int16_t>(d, p.uv + i * 4)) / 4096, float(Read<int16_t>(d, p.uv + i * 4 + 2)) / 4096 } : Corner{ at, Read<float>(d, p.uv + i * 8), Read<float>(d, p.uv + i * 8 + 4) };
                };
                size_t from = 0;
                for (const size_t corners : p.strips)
                {
                    for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                    {
                        Piece t{ check->second, { corner(i), corner(i + 1), corner(i + 2) }, {} };
                        const Point a = Less(t.c[1].p, t.c[0].p), b = Less(t.c[2].p, t.c[0].p);
                        const Point n{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
                        const float l = Length(n) * ((i - from) % 2 ? -1.0f : 1.0f); // (every other triangle of a strip goes round the other way)
                        const bool sane = std::all_of(t.c, t.c + 3, [](const Corner& c) { return std::fabs(c.p.x) < 5e4f && std::fabs(c.p.y) < 5e4f && std::fabs(c.p.z) < 5e4f && std::fabs(c.u) < 64 && std::fabs(c.v) < 64; });
                        if (sane && std::fabs(l) > 1e-6f)
                            t.normal = { n.x / l, n.y / l, n.z / l }, out.push_back(t);
                    }
                    from += corners;
                }
            });
    return out;
}

inline std::vector<LampHead> Heads(std::span<const uint8_t> models)
{
    const std::vector<Piece> pieces = Pieces(models);
    std::vector<LampHead> out;
    std::vector<std::pair<Point, Point>> spots; // where a lamp's point is drawn, and the way it looks there
    for (const LampPicture& l : kLampPictures)
    {
        std::vector<const Piece*> own;
        for (const Piece& t : pieces)
        {
            if (t.picture != l.picture)
                continue;
            const auto [u0, u1] = std::minmax({ t.c[0].u, t.c[1].u, t.c[2].u });
            const auto [v0, v1] = std::minmax({ t.c[0].v, t.c[1].v, t.c[2].v });
            if (l.u1 > 0)
            {
                if (u0 >= l.u && u1 <= l.u1 && v0 >= l.v && v1 <= l.v1)
                    own.push_back(&t);
                continue;
            }
            const Corner &a = t.c[0], &b = t.c[1], &c = t.c[2];
            const float turn = (b.v - c.v) * (a.u - c.u) + (c.u - b.u) * (a.v - c.v);
            if (std::fabs(turn) < 1e-9f)
                continue;
            for (float u = l.u + std::ceil(u0 - l.u - .01f); u <= u1 + .01f; u++) // (the picture may come again and again)
                for (float v = l.v + std::ceil(v0 - l.v - .01f); v <= v1 + .01f; v++)
                {
                    const float p = ((b.v - c.v) * (u - c.u) + (c.u - b.u) * (v - c.v)) / turn, q = ((c.v - a.v) * (u - c.u) + (a.u - c.u) * (v - c.v)) / turn, r = 1 - p - q;
                    if (std::min({ p, q, r }) >= -1e-3f)
                        spots.push_back({ { a.p.x * p + b.p.x * q + c.p.x * r, a.p.y * p + b.p.y * q + c.p.y * r, a.p.z * p + b.p.z * q + c.p.z * r }, t.normal });
                }
        }
        // a body: the triangles that share a corner
        Groups body(own.size());
        std::map<std::tuple<int, int, int>, size_t> corners;
        for (size_t i = 0; i < own.size(); i++)
            for (const Corner& c : own[i]->c)
                body.Join(i, corners.try_emplace({ int(std::lround(c.p.x * 50)), int(std::lround(c.p.y * 50)), int(std::lround(c.p.z * 50)) }, i).first->second);
        std::map<size_t, Found> found;
        for (size_t i = 0; i < own.size(); i++)
        {
            Found& f = found[body.Of(i)];
            f.Turn(own[i]->normal);
            for (const Corner& c : own[i]->c)
                f.Add(c.p);
        }
        for (const auto& [i, f] : found)
            out.push_back(f.Head());
    }
    // points: what is no further than a hand or two from the next is one lamp (a lens is of several triangles, a lantern has four sides)
    std::sort(spots.begin(), spots.end(), [](const auto& a, const auto& b) { return a.first.x < b.first.x; });
    Groups close(spots.size());
    for (size_t i = 0; i < spots.size(); i++)
        for (size_t k = i + 1; k < spots.size() && spots[k].first.x - spots[i].first.x < .35f; k++)
            if (Length(Less(spots[k].first, spots[i].first)) < .35f)
                close.Join(i, k);
    std::map<size_t, Found> found;
    for (size_t i = 0; i < spots.size(); i++)
        found[close.Of(i)].Add(spots[i].first), found[close.Of(i)].Turn(spots[i].second);
    for (const auto& [i, f] : found)
        out.push_back(f.Head());
    return out;
}
}

// The lights beside this layout, each with its lamps. file: the course's
inline CourseLights MakeCourseLights(std::span<const uint8_t> file, uint32_t course)
{
    using namespace lamps;
    CourseLights out;
    LightsBeside(course, [&](const TrackLight& l) { out.lights.push_back({ l }); });
    const std::span<const uint8_t> models = CourseModels(file);
    if (out.lights.empty() || models.empty())
        return out;
    // a lamp belongs to the nearest light that looks along with it (one that looks down has lanterns and globes)
    std::vector<std::vector<LampHead>> own(out.lights.size());
    const auto beside = [](const LampHead& h, const TrackLight& l, float metres) { return std::hypot(h.at.x - l.x, h.at.z - l.z) < metres && std::fabs(h.at.y - l.y) < 6.5f; };
    const std::vector<LampHead> heads = Heads(models);
    for (LampHead h : heads)
    {
        size_t which = own.size();
        float best = 1e9f, side = 0;
        for (size_t i = 0; i < out.lights.size(); i++)
        {
            const TrackLight& l = out.lights[i].light;
            if (!beside(h, l, 4))
                continue;
            constexpr float d = 3.14159265f / 180;
            const float along = Dot(h.face, { std::sin(l.yaw * d) * std::cos(l.pitch * d), std::sin(l.pitch * d), std::cos(l.yaw * d) * std::cos(l.pitch * d) });
            const float away = Length(Less(h.at, { l.x, l.y, l.z }));
            if (away < best && (Dot(h.face, h.face) < .5f || l.pitch < -70 || std::fabs(along) > .25f))
                best = away, which = i, side = l.pitch < -70 ? 0.0f : along < 0 ? -1.0f : 1.0f;
        }
        if (which < own.size())
            h.face = { h.face.x * side, h.face.y * side, h.face.z * side }, own[which].push_back(h);
    }
    for (size_t i = 0; i < own.size(); i++)
    {
        CourseLight& l = out.lights[i];
        l.first = int(out.heads.size()), l.count = int(own[i].size());
        out.heads.insert(out.heads.end(), own[i].begin(), own[i].end());
        if (l.count == 1) // (its one lamp lights the road from where it is)
            l.light.x = own[i][0].at.x, l.light.y = own[i][0].at.y, l.light.z = own[i][0].at.z;
        l.shines = l.count || std::none_of(heads.begin(), heads.end(), [&](const LampHead& h) { return beside(h, l.light, 2.5f); });
    }
    return out;
}
}
