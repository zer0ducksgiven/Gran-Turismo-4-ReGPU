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
// A lamp on a picture (casters::Pictures::Check): a point of it (u1 0) with how far its glass goes from there, or a part of it, whose
// triangles that hang together are one lamp
struct LampPicture
{
    uint32_t picture;
    float u, v, u1 = 0, v1 = 0;
    float wide = .47f, high = .47f; // half the glass's width and height on the picture, which is round, or
    bool square = false;
    bool lamp = true; // else a thing that the author's list has lights on, and that does not shine
};
inline constexpr LampPicture kLampPictures[] = {
    // a lens that has a picture for itself
    { 0x767281A7u, .5f, .5f }, { 0x01C702A5u, .5f, .5f }, { 0x1ABD6A4Fu, .5f, .5f }, { 0xD28A2106u, .5f, .5f }, { 0xBA81B353u, .5f, .5f }, { 0xD0475DB6u, .5f, .5f }, // apricot, icerace; autumn, mini; deepforest; grandvalley; highspeedring
    { 0xEA2C7479u, .5f, .5f }, { 0xA4BE1FCEu, .5f, .5f }, { 0xF29541D1u, .5f, .5f }, { 0x2E11E84Bu, .5f, .5f }, { 0xDECCA224u, .5f, .5f }, { 0xAECA70BDu, .5f, .5f }, { 0xC210D43Bu, .5f, .5f }, // gymkhana, gymkhana_super; 20r60r; grandcanyon; new_fisco; motegi
    { 0xFCDFB3B6u, .5f, .5f }, { 0x4B935FDEu, .5f, .5f }, { 0x9640384Cu, .5f, .5f }, { 0xC4809432u, .5f, .5f }, { 0x2E86AA49u, .5f, .5f }, { 0xECCC1209u, .5f, .5f }, // testcourse; smtsouth; seattle; trialmt
    { 0x9EFC3685u, .5f, .45f, 0, 0, .36f, .36f }, { 0x12F9334Au, .5f, .6f, 0, 0, .42f, .36f, true }, { 0xD66C6797u, .45f, .55f, 0, 0, .42f, .36f, true }, { 0x68E2E592u, .5f, .6f, 0, 0, .42f, .36f, true }, // icerace; ss_rialt
    // one beside other things
    { 0x9CC60587u, .37f, .25f, 0, 0, .12f, .24f }, { 0x513EAB44u, .37f, .27f, 0, 0, .12f, .24f }, { 0x46CA74FEu, .37f, .27f, 0, 0, .12f, .24f }, { 0x0AF184D6u, .5f, .25f, 0, 0, .47f, .24f }, { 0x74E57753u, .5f, .25f, 0, 0, .47f, .24f }, { 0x2402158Cu, .77f, .5f, 0, 0, .2f, .42f }, // testcourse; tsukuba, tsukuba_wet; midfield; new_fisco
    { 0x78ADFDBEu, .25f, .67f, 0, 0, .22f, .31f }, { 0x78ADFDBEu, .87f, .82f, 0, 0, .11f, .12f, true }, { 0x78ADFDBEu, .87f, .5f, 0, 0, .11f, .12f, true }, { 0xA4D11E05u, .78f, .47f, 0, 0, .17f, .44f }, { 0x330C4BABu, .78f, .47f, 0, 0, .17f, .44f }, // sarthe; kashiwa
    { 0xFD1E24B6u, .25f, .5f, 0, 0, .22f, .44f }, { 0xFD1E24B6u, .75f, .5f, 0, 0, .22f, .44f }, { 0x9E1D3E16u, .25f, .5f, 0, 0, .22f, .44f }, { 0x9E1D3E16u, .75f, .5f, 0, 0, .22f, .44f }, { 0x12F5012Cu, .25f, .5f, 0, 0, .22f, .44f }, { 0x12F5012Cu, .75f, .5f, 0, 0, .22f, .44f }, // new_fisco; oval; motegi
    // many painted on one: the row on sarthe's building, infineon's three boards, autumn's tower, the round towers of motegi and the oval (every other row)
    { 0x63FEFC29u, .1f, .5f, 0, 0, .08f, .4f }, { 0x63FEFC29u, .3f, .5f, 0, 0, .08f, .4f }, { 0x63FEFC29u, .5f, .5f, 0, 0, .08f, .4f }, { 0x63FEFC29u, .7f, .5f, 0, 0, .08f, .4f }, { 0x63FEFC29u, .9f, .5f, 0, 0, .08f, .4f },
    { 0xF3D5E930u, .08f, .22f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .28f, .22f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .5f, .22f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .72f, .22f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .92f, .22f, 0, 0, .065f, .13f },
    { 0xF3D5E930u, .08f, .74f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .28f, .74f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .5f, .74f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .72f, .74f, 0, 0, .065f, .13f }, { 0xF3D5E930u, .92f, .74f, 0, 0, .065f, .13f },
    { 0x541757C2u, .14f, .17f, 0, 0, .05f, .1f }, { 0x541757C2u, .38f, .17f, 0, 0, .05f, .1f }, { 0x541757C2u, .65f, .17f, 0, 0, .05f, .1f }, { 0x541757C2u, .9f, .17f, 0, 0, .05f, .1f }, { 0x541757C2u, .14f, .52f, 0, 0, .05f, .1f }, { 0x541757C2u, .38f, .52f, 0, 0, .05f, .1f }, { 0x541757C2u, .65f, .52f, 0, 0, .05f, .1f }, { 0x541757C2u, .9f, .52f, 0, 0, .05f, .1f },
    { 0xAF14580Au, .095f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .2f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .28f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .385f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .595f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .7f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .78f, .2f, 0, 0, .035f, .12f }, { 0xAF14580Au, .885f, .2f, 0, 0, .035f, .12f },
    { 0xAF14580Au, .095f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .2f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .28f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .385f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .595f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .7f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .78f, .7f, 0, 0, .035f, .12f }, { 0xAF14580Au, .885f, .7f, 0, 0, .035f, .12f },
    { 0x3C70529Fu, .205f, .165f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .438f, .165f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .645f, .165f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .205f, .375f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .438f, .375f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .645f, .375f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .205f, .53f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .438f, .53f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .645f, .53f, 0, 0, .045f, .05f },
    { 0x3C70529Fu, .205f, .68f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .438f, .68f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .645f, .68f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .205f, .845f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .438f, .845f, 0, 0, .045f, .05f }, { 0x3C70529Fu, .645f, .845f, 0, 0, .045f, .05f },
    { 0x251D6359u, .25f, .13f, 0, 0, .17f, .11f }, { 0x251D6359u, .72f, .13f, 0, 0, .17f, .11f }, { 0x251D6359u, .25f, .6f, 0, 0, .17f, .11f }, { 0x251D6359u, .72f, .6f, 0, 0, .17f, .11f }, { 0x517B4E6Bu, .25f, .13f, 0, 0, .17f, .11f }, { 0x517B4E6Bu, .72f, .13f, 0, 0, .17f, .11f }, { 0x517B4E6Bu, .25f, .6f, 0, 0, .17f, .11f }, { 0x517B4E6Bu, .72f, .6f, 0, 0, .17f, .11f },
    { 0xEA7B8E41u, .25f, .13f, 0, 0, .17f, .11f }, { 0xEA7B8E41u, .72f, .13f, 0, 0, .17f, .11f }, { 0xEA7B8E41u, .25f, .6f, 0, 0, .17f, .11f }, { 0xEA7B8E41u, .72f, .6f, 0, 0, .17f, .11f },
    // heads and glasses that are a body: tsukuba's and the old fisco's street lamps, seattle's globes, paris_tarmac's lanterns, infineon's floodlights, kashiwa's, seattle's and Monaco's street lamps
    { 0x513EAB44u, -.01f, .5f, .26f, .86f }, { 0x46CA74FEu, -.01f, .5f, .26f, .86f }, { 0x299067D6u, -9, -9, 9, 9 }, { 0x59E5F4CEu, -9, -9, 9, 9 },
    { 0xAE4A8E5Du, -.01f, .49f, .51f, 1.01f }, { 0xB251A387u, .76f, .49f, 1.01f, 1.01f }, { 0x1E7ED836u, -.01f, .05f, .46f, 1.01f }, { 0xA4D11E05u, .85f, .12f, .9f, .15f }, { 0x330C4BABu, .85f, .12f, .9f, .15f }, { 0x97EAEF05u, .49f, .75f, 1.01f, 1.01f }, { 0x0A09817Au, .45f, .95f, .55f, 1.05f },
    // Tokyo's, Seoul's, Suzuka's (the spot lamps, the street lamps), Mid-Field's, Grand Valley's, Deep Forest's and Trial Mountain's tunnels, Monaco's tunnel, Capri's, Louisburg's lanterns
    { 0x80EE9FD1u, .5f, .55f, 0, 0, .45f, .4f }, { 0xAA93F69Au, .6f, .64f, 0, 0, .33f, .32f, true },
    { 0x383A648Eu, .75f, .5f, 0, 0, .23f, .45f }, { 0x67F5EC51u, .12f, .17f, 0, 0, .1f, .13f }, { 0x38EE7991u, .12f, .13f, 0, 0, .11f, .1f },
    { 0x4A3EC877u, .5f, .5f, 0, 0, .42f, .42f }, { 0xEF17C0D5u, .5f, .5f, 0, 0, .42f, .42f },
    { 0xA5015F15u, .5f, .55f, 0, 0, .48f, .42f }, { 0x23493F57u, .93f, .13f, 0, 0, .05f, .12f }, { 0x69B51976u, .93f, .13f, 0, 0, .05f, .12f }, { 0xD6DB05B5u, .5f, .5f, 0, 0, .42f, .42f, true }, { 0xCBAD4653u, .5f, .5f, 0, 0, .15f, .12f, true },
    { 0x74AFE3DDu, .26f, .25f, 0, 0, .21f, .2f, true }, { 0x74AFE3DDu, .75f, .25f, 0, 0, .21f, .2f, true },
    { 0xAC18EBC3u, .105f, .85f, 0, 0, .1f, .15f }, { 0xAC18EBC3u, .9f, .85f, 0, 0, .1f, .15f }, { 0x3EB01BBAu, .6f, .15f, 0, 0, .1f, .15f }, { 0x85C7141Du, .5f, .35f, 0, 0, .48f, .36f },
    { 0x94F3EBC3u, .105f, .85f, 0, 0, .1f, .15f }, { 0x94F3EBC3u, .9f, .85f, 0, 0, .1f, .15f }, { 0xFD9100BAu, .6f, .15f, 0, 0, .1f, .15f }, { 0x1C32731Du, .5f, .35f, 0, 0, .48f, .36f }, // (the same the other way round)
    { 0x40ECF043u, .5f, .16f, 0, 0, .36f, .09f },
    // Grand Valley's tunnels, where it is the only one lit of the two on their walls
    { 0xC92064C2u, .5f, .5f, 0, 0, .46f, .46f, true }, { 0x9B0C378Bu, .5f, .5f, 0, 0, .46f, .46f, true },
    // the loudspeakers on Suzuka's fence
    { 0x99373D84u, .5f, .5f, 0, 0, 0, 0, false, false },
};
struct LampHead
{
    roofs::Point at, face; // face: the way its glass looks or the opposite one, length 1; 0: every way (a globe)
    uint32_t glass = 0, panes = 0; // in CourseLights::glass (in what Heads gives: in its own)
    bool lamp = true;              // (LampPicture's)
};
// A triangle that a lamp's glass is on
struct LampPane
{
    struct Corner
    {
        roofs::Point p;
        float u, v; // where on the glass: its edge is 1 from its middle
    } c[3];
    uint32_t shape, model;                // the shape that has it and the model that draws that, by their numbers in the course's set
    bool square, body;                    // body: all of it is glass
    bool oneSide;                         // seen from where its corners go round the way the head looks
};
struct CourseLight
{
    TrackLight light;
    int first = 0, count = 0; // its lamps in CourseLights::heads; the way they look is the light's side by now
    bool shines = true;       // without lamps of its own: where it is, something shines (else the lamps there are others')
    bool tunnel = false;      // of a tunnel: not in the author's list (TunnelLight)
};
struct CourseLights
{
    std::vector<CourseLight> lights;
    std::vector<LampHead> heads;
    std::vector<LampPane> glass; // all lamps', one after the other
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
    bool card = false; // cut out of a flat picture: seen from both sides, whichever way it stands
    bool lamp = true;
    void Add(const Point& p)
    {
        low = { std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z) }, high = { std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z) };
    }
    void Turn(const Point& a) { normal = { normal.x + a.x, normal.y + a.y, normal.z + a.z }, n++; }
    LampHead Head() const
    {
        const float l = Length(normal);
        const bool flat = l > n * .5f && !card;
        return { { (low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2 }, flat ? Point{ normal.x / l, normal.y / l, normal.z / l } : Point{}, 0, 0, lamp };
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
    bool card;             // (Found::card)
    uint32_t shape, model; // (LampPane's)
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
                        Piece t{ check->second, { corner(i), corner(i + 1), corner(i + 2) }, {}, !s.solid, s.number, s.model };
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

inline std::vector<LampHead> Heads(std::span<const uint8_t> models, std::vector<LampPane>* glass = nullptr)
{
    const std::vector<Piece> pieces = Pieces(models);
    std::vector<LampHead> out;
    std::vector<std::pair<Point, LampPane>> panes; // with where the glass has its middle
    const auto pane = [](const Piece& t, bool square, bool body, auto&& on) {
        LampPane p{ {}, t.shape, t.model, square, body, false };
        for (int k = 0; k < 3; k++)
        {
            const auto [u, v] = on(t.c[k]);
            p.c[k] = { t.c[k].p, u, v };
        }
        return p;
    };
    const auto keep = [&](LampHead h, const std::vector<LampPane>& own) {
        if (glass)
            h.glass = uint32_t(glass->size()), h.panes = uint32_t(own.size()), glass->insert(glass->end(), own.begin(), own.end());
        out.push_back(h);
    };
    std::vector<std::tuple<Point, Point, bool, bool>> spots; // where a lamp's point is drawn, and the way it looks there; Found's card and lamp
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
            for (float u = l.u + std::ceil(u0 - l.u - l.wide); u < u1 + l.wide; u++)
                for (float v = l.v + std::ceil(v0 - l.v - l.high); v < v1 + l.high; v++)
                {
                    const float p = ((b.v - c.v) * (u - c.u) + (c.u - b.u) * (v - c.v)) / turn, q = ((c.v - a.v) * (u - c.u) + (a.u - c.u) * (v - c.v)) / turn, r = 1 - p - q;
                    if (std::min({ p, q, r }) > -4) // (a middle further off this triangle is not told well by it)
                        panes.push_back({ { a.p.x * p + b.p.x * q + c.p.x * r, a.p.y * p + b.p.y * q + c.p.y * r, a.p.z * p + b.p.z * q + c.p.z * r },
                            pane(t, l.square, false, [&](const Corner& k) { return std::pair((k.u - u) / l.wide, (k.v - v) / l.high); }) });
                }
            for (float u = l.u + std::ceil(u0 - l.u - .01f); u <= u1 + .01f; u++) // (the picture may come again and again)
                for (float v = l.v + std::ceil(v0 - l.v - .01f); v <= v1 + .01f; v++)
                {
                    const float p = ((b.v - c.v) * (u - c.u) + (c.u - b.u) * (v - c.v)) / turn, q = ((c.v - a.v) * (u - c.u) + (a.u - c.u) * (v - c.v)) / turn, r = 1 - p - q;
                    if (std::min({ p, q, r }) >= -1e-3f)
                        spots.push_back({ { a.p.x * p + b.p.x * q + c.p.x * r, a.p.y * p + b.p.y * q + c.p.y * r, a.p.z * p + b.p.z * q + c.p.z * r }, t.normal, t.card, l.lamp });
                }
        }
        // a body: the triangles that share a corner
        Groups body(own.size());
        std::map<std::tuple<int, int, int>, size_t> corners;
        for (size_t i = 0; i < own.size(); i++)
            for (const Corner& c : own[i]->c)
                body.Join(i, corners.try_emplace({ int(std::lround(c.p.x * 50)), int(std::lround(c.p.y * 50)), int(std::lround(c.p.z * 50)) }, i).first->second);
        std::map<size_t, Found> found;
        std::map<size_t, std::vector<LampPane>> parts;
        for (size_t i = 0; i < own.size(); i++)
        {
            Found& f = found[body.Of(i)];
            f.Turn(own[i]->normal), f.card |= own[i]->card;
            for (const Corner& c : own[i]->c)
                f.Add(c.p);
            parts[body.Of(i)].push_back(pane(*own[i], false, true, [](const Corner&) { return std::pair(.5f, 0.0f); }));
        }
        for (const auto& [i, f] : found)
            keep(f.Head(), parts[i]);
    }
    // points: what is no further than a hand or two from the next is one lamp (a lens is of several triangles, a lantern has four sides)
    std::sort(spots.begin(), spots.end(), [](const auto& a, const auto& b) { return std::get<0>(a).x < std::get<0>(b).x; });
    Groups close(spots.size());
    for (size_t i = 0; i < spots.size(); i++)
        for (size_t k = i + 1; k < spots.size() && std::get<0>(spots[k]).x - std::get<0>(spots[i]).x < .35f; k++)
            if (Length(Less(std::get<0>(spots[k]), std::get<0>(spots[i]))) < .35f)
                close.Join(i, k);
    std::map<size_t, Found> found;
    for (size_t i = 0; i < spots.size(); i++)
    {
        Found& f = found[close.Of(i)];
        f.Add(std::get<0>(spots[i])), f.Turn(std::get<1>(spots[i])), f.card |= std::get<2>(spots[i]), f.lamp &= std::get<3>(spots[i]);
    }
    // each pane is the lamp's whose middle it has
    std::vector<LampHead> lamp;
    for (const auto& [i, f] : found)
        lamp.push_back(f.Head());
    std::vector<std::vector<LampPane>> own(lamp.size());
    if (glass)
        for (const auto& [middle, p] : panes)
        {
            size_t which = lamp.size();
            float best = .5f;
            for (size_t i = 0; i < lamp.size(); i++)
                if (std::fabs(lamp[i].at.x - middle.x) < best)
                    if (const float away = Length(Less(lamp[i].at, middle)); away < best)
                        best = away, which = i;
            if (which < lamp.size())
                own[which].push_back(p);
        }
    for (size_t i = 0; i < lamp.size(); i++)
        keep(lamp[i], own[i]);
    return out;
}
}

// The light of a tunnel's lamp. The author's list has the lights of some tunnels and none in others (both of Grand Valley's), as GT4 has painted
// what they light: so it is a weak one, for what drives past below it, and what counts is that the lamp shines
inline TrackLight TunnelLight(const roofs::Point& at) { return { at.x, at.y, at.z, 0xFFC878, .45f, 11.0f, 0.0f, -90.0f, 80.0f, 1110, 360 }; }
inline constexpr float kTunnelSky = .12f; // (what is under a roof and sees more of the sky than this: a bridge's, a stand's)

// The lights beside this layout, each with its lamps. file: the course's; roofs: what it has overhead, for the lamps of its tunnels
inline CourseLights MakeCourseLights(std::span<const uint8_t> file, uint32_t course, const RoofMap* roofs = nullptr)
{
    using namespace lamps;
    CourseLights out;
    LightsBeside(course, [&](const TrackLight& l) { out.lights.push_back({ l }); });
    const std::span<const uint8_t> models = CourseModels(file);
    const bool tunnels = roofs && roofs->Any() && !roofs->open.empty();
    if ((out.lights.empty() && !tunnels) || models.empty())
        return out;
    // a lamp belongs to the nearest light that looks along with it (one that looks down has lanterns and globes)
    std::vector<std::vector<LampHead>> own(out.lights.size());
    const auto beside = [](const LampHead& h, const TrackLight& l, float metres) { return std::hypot(h.at.x - l.x, h.at.z - l.z) < metres && std::fabs(h.at.y - l.y) < 6.5f; };
    std::vector<LampPane> glass;
    const std::vector<LampHead> heads = Heads(models, &glass);
    for (LampHead h : heads)
    {
        if (!h.lamp)
            continue;
        size_t which = own.size();
        float best = 1e9f, side = 0;
        for (size_t i = 0; i < out.lights.size(); i++)
        {
            const TrackLight& l = out.lights[i].light;
            if (out.lights[i].tunnel || !beside(h, l, 4))
                continue;
            constexpr float d = 3.14159265f / 180;
            const float along = Dot(h.face, { std::sin(l.yaw * d) * std::cos(l.pitch * d), std::sin(l.pitch * d), std::cos(l.yaw * d) * std::cos(l.pitch * d) });
            const float away = Length(Less(h.at, { l.x, l.y, l.z }));
            if (away < best && (Dot(h.face, h.face) < .5f || l.pitch < -70 || std::fabs(along) > .25f))
                best = away, which = i, side = l.pitch < -70 ? 0.0f : along < 0 ? -1.0f : 1.0f;
        }
        // (a lamp stands out from its wall: the sky is asked for below it, where the road is)
        if (which == own.size() && tunnels && roofs->Under(h.at.x, h.at.y - 1.5f, h.at.z) && roofs->Open(h.at.x, h.at.y - 1.5f, h.at.z) < kTunnelSky)
            out.lights.push_back({ TunnelLight(h.at), 0, 0, true, true }), own.push_back({ h });
        else if (which < own.size())
            h.face = { h.face.x * side, h.face.y * side, h.face.z * side }, own[which].push_back(h);
    }
    for (size_t i = 0; i < own.size(); i++)
    {
        CourseLight& l = out.lights[i];
        l.first = int(out.heads.size()), l.count = int(own[i].size());
        for (LampHead h : own[i])
        {
            // (seen from the side it looks to)
            const bool side = Dot(h.face, h.face) > .5f && l.light.pitch >= -70;
            const uint32_t from = std::exchange(h.glass, uint32_t(out.glass.size()));
            for (uint32_t k = 0; k < h.panes; k++)
            {
                LampPane t = glass[from + k];
                const Point a = Less(t.c[1].p, t.c[0].p), b = Less(t.c[2].p, t.c[0].p);
                t.oneSide = side;
                if (side && Dot({ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }, h.face) > 0)
                    std::swap(t.c[1], t.c[2]);
                out.glass.push_back(t);
            }
            out.heads.push_back(h);
        }
        if (l.count == 1) // (its one lamp lights the road from where it is)
            l.light.x = own[i][0].at.x, l.light.y = own[i][0].at.y, l.light.z = own[i][0].at.z;
        l.shines = l.count || std::none_of(heads.begin(), heads.end(), [&](const LampHead& h) { return beside(h, l.light, 2.5f); });
    }
    return out;
}

// Where a tunnel's lamps light it (RoofMap::lit): GT4 has painted their light there, and only there does it stay at night. A wood's roof of
// leaves keeps the sky out as well, and a tunnel without lamps, or with some that aren't known, is dark
inline void LitUnder(RoofMap& m, const CourseLights& lights)
{
    constexpr int side = RoofMap::kSide;
    constexpr float kNear = 16, kFar = 28; // metres
    m.lit.assign(m.tops.size(), 0);
    if (m.open.empty())
        return;
    const auto light = [&](const roofs::Point& p) {
        if (!m.Under(p.x, p.y - 1.5f, p.z) || m.Open(p.x, p.y - 1.5f, p.z) > .3f)
            return;
        for (int z = int(std::floor(p.z - kFar - m.z0)); z <= int(p.z + kFar - m.z0); z++)
            for (int x = int(std::floor(p.x - kFar - m.x0)); x <= int(p.x + kFar - m.x0); x++)
                if (x >= 0 && z >= 0 && x < m.nx * side && z < m.nz * side)
                    if (const uint32_t t = m.tiles[size_t(z / side) * m.nx + x / side])
                    {
                        uint8_t& at = m.lit[(size_t(t - 1) * side + z % side) * side + x % side];
                        const float away = std::hypot(m.x0 + x + .5f - p.x, m.z0 + z + .5f - p.z);
                        at = std::max(at, uint8_t(std::clamp((kFar - away) / (kFar - kNear), 0.0f, 1.0f) * 255));
                    }
    };
    for (const LampHead& h : lights.heads)
        light(h.at);
    for (const CourseLight& l : lights.lights)
        if (!l.count && l.shines)
            light({ l.light.x, l.light.y, l.light.z });
}
}
