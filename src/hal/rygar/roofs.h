#pragma once
// What a course has overhead: tunnels, bridges, the roofs of stands and pits. A map of it from above, made of the course as it is
// drawn (the solid parts of its file's first model set) when a race with weather loads: for each metre, how high the topmost thing over it is. Who
// stands lower than that is sheltered. One map for all of the weather: each drop's and each flake's own place, what lies on the
// ground, the tyres, the sound.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "hal/model_program.h"

namespace hal::rygar
{
struct RoofMap
{
    static constexpr int kSide = 16;         // cells of a metre in a tile, both ways
    static constexpr float kStep = .05f;     // metres a unit of height
    static constexpr float kHead = 2;        // what is no higher than that over a place is no roof of it (as in the shader)
    float x0 = 0, z0 = 0, low = 0;           // the first cell's corner, the height of 1
    int nx = 0, nz = 0;                      // tiles
    std::vector<uint32_t> tiles;             // nx * nz: 0 open, else its number in tops from 1
    std::vector<uint16_t> tops;              // kSide * kSide a tile, row (z) by row: 0 open, kWall, else the height
    static constexpr uint16_t kWall = 1;     // no roof, but the wall beside one: nothing is blown in from there (Shut in the shader)
    std::vector<uint8_t> open;               // for each of the tops how much of the sky is seen from below it, 255: all (OpenUnder in sunlight.h)
    std::vector<uint8_t> lit;                // and how near a tunnel's lamps are there, 255: right below them (LitUnder in lamp_heads.h)

    bool Any() const { return !tops.empty(); }
    float Top(float x, float z) const // -infinity: the open sky
    {
        constexpr float none = -std::numeric_limits<float>::infinity();
        const int cx = int(std::floor(x - x0)), cz = int(std::floor(z - z0));
        if (cx < 0 || cz < 0 || cx >= nx * kSide || cz >= nz * kSide)
            return none;
        const uint32_t t = tiles[size_t(cz / kSide) * nx + cx / kSide];
        const uint16_t v = t ? tops[(size_t(t - 1) * kSide + cz % kSide) * kSide + cx % kSide] : 0;
        return v > kWall ? low + v * kStep : none;
    }
    bool Under(float x, float y, float z) const { return Top(x, z) > y + kHead; }
    // How much of the sky is seen there: 1, but for what is under a roof
    float Open(float x, float y, float z) const
    {
        if (open.empty() || !Under(x, y, z))
            return 1;
        const int cx = int(std::floor(x - x0)), cz = int(std::floor(z - z0));
        return open[(size_t(tiles[size_t(cz / kSide) * nx + cx / kSide] - 1) * kSide + cz % kSide) * kSide + cx % kSide] / 255.0f;
    }
};

namespace roofs
{
struct Point
{
    float x, y, z;
};
struct Triangle
{
    Point p[3];
};
template <class T> T Read(std::span<const uint8_t> d, size_t at)
{
    T v{};
    if (at <= d.size() && d.size() - at >= sizeof v)
        memcpy(&v, d.data() + at, sizeof v);
    return v;
}
// The triangles of a model set's shapes. A shape's packets are what VIF1 unpacks for VU1: the corners at 0 on, and behind them the
// strips: how many, and of each three times its triangles. A shape with a scale has whole numbers for its corners, in pieces of 32,
// 16 and 8 bits, mostly each the difference to the one before (VIF1's mode 2, from its row registers); one without has floats
// Each packet of them: its corners, its strips (how many corners each has), its texture's number in the model's set, and where its
// colours are (four bytes a corner, 0: none)
struct Packet
{
    std::vector<Point> v;
    std::vector<size_t> strips;
    uint32_t texture = 0;
    size_t colours = 0;
    uint32_t colourSize = 4; // (or 3)
    size_t coloursTo = 0;    // a shape that turns into another one with the distance (a lamp's rays): the other's, four bytes each. 0: none
    size_t uv = 0;           // where on the texture each corner is: two floats, or (uvWhole) two 16-bit numbers in 4096ths. 0: none
    bool uvWhole = false;
};
// inGame: d is the game's memory, where a packet's place is its address
template <class Each> void ShapePackets(std::span<const uint8_t> d, uint32_t shape, Each&& each, bool inGame = false)
{
    const float scale = Read<float>(d, shape + 4);
    Packet one;
    std::vector<Point>& v = one.v;
    int32_t row[4]{};
    for (uint32_t k = 0; k < Read<uint16_t>(d, shape + 10); k++)
    {
        size_t at = inGame ? Read<uint32_t>(d, shape + 16 + k * 8) & 0x0FFFFFFF : size_t(shape) + Read<uint32_t>(d, shape + 16 + k * 8);
        const size_t end = std::min(at + size_t(Read<uint16_t>(d, shape + 20 + k * 8)) * 16, d.size());
        uint32_t mode = 0;
        v.clear(), one.strips.clear(), one.texture = Read<uint16_t>(d, shape + 22 + k * 8), one.colours = one.coloursTo = one.uv = 0;
        while (at + 4 <= end)
        {
            const uint32_t w = Read<uint32_t>(d, at), command = w >> 24 & 0x7F;
            at += 4;
            if ((command & 0x60) == 0x60)
            {
                const uint32_t n = w >> 16 & 0xFF ? w >> 16 & 0xFF : 256, parts = (command >> 2 & 3) + 1, bits = (command & 3) == 3 ? 16 : parts * (32u >> (command & 3));
                const size_t size = (size_t(n) * bits / 8 + 3) & ~size_t(3);
                if (at + size > end)
                    return;
                if ((w & 0x3FF) == (scale > 0 ? v.size() : 0) && parts == 3 && (command & 3) < 3 && v.size() < 0x40)
                    for (uint32_t i = 0; i < n; i++)
                    {
                        float p[3];
                        for (int a = 0; a < 3; a++)
                        {
                            const uint32_t each_ = 4u >> (command & 3);
                            const size_t from = at + (i * 3 + a) * each_;
                            if (!(scale > 0))
                            {
                                p[a] = each_ == 4 ? Read<float>(d, from) : 0;
                                continue;
                            }
                            int32_t c = each_ == 4 ? Read<int32_t>(d, from) : each_ == 2 ? Read<int16_t>(d, from) : Read<int8_t>(d, from);
                            if (mode)
                                c = int32_t(uint32_t(c) + uint32_t(row[a]));
                            if (mode == 2)
                                row[a] = c;
                            p[a] = float(c) * scale;
                        }
                        v.push_back({ p[0], p[1], p[2] });
                    }
                else if (((command & 0x6F) == 0x6E || (command & 0x6F) == 0x6A) && (w & 0x3FF) == 0x80 && n >= v.size() && !v.empty())
                    one.colours = at, one.colourSize = parts;
                else if ((command & 0x6F) == 0x6E && (w & 0x3FF) == 0xA0 && n >= v.size() && !v.empty())
                    one.coloursTo = at;
                else if (((command & 0x6F) == 0x64 || (command & 0x6F) == 0x65) && (w & 0x3FF) == 0x40 && n >= v.size() && !v.empty())
                    one.uv = at, one.uvWhole = (command & 3) == 1;
                else if ((command & 0x6F) == 0x62 && !v.empty())
                    for (uint32_t s = 1; s <= d[at] && s < n; s++)
                        one.strips.push_back(size_t(d[at + s]) / 3 + 2);
                at += size;
            }
            else if (command == 5)
                mode = w & 3;
            else if (command == 0x20)
                at += 4;
            else if (command == 0x30 || command == 0x31)
            {
                if (command == 0x30)
                    row[0] = Read<int32_t>(d, at), row[1] = Read<int32_t>(d, at + 4), row[2] = Read<int32_t>(d, at + 8);
                at += 16;
            }
            else if (command > 0x17)
                break; // (none of a shape's)
        }
        each(one);
    }
}
inline void ShapeTriangles(std::span<const uint8_t> d, uint32_t shape, std::vector<Triangle>& to)
{
    ShapePackets(d, shape, [&](const Packet& p) {
        size_t from = 0;
        for (const size_t corners : p.strips)
        {
            for (size_t i = from; i + 2 < std::min(from + corners, p.v.size()); i++)
                to.push_back({ { p.v[i], p.v[i + 1], p.v[i + 2] } });
            from += corners;
        }
    });
}
// What a model's program draws: a shape, and where (rows: its axes, its place). solid: not what is drawn with an alpha test, which
// is the leaves of trees, fences, nets and people, nor what writes no depth, which is shadows, light and glass (steps 0x1C, 0x25)
struct Matrix
{
    float m[4][3] = { { 1 }, { 0, 1 }, { 0, 0, 1 }, {} };
    bool operator==(const Matrix&) const = default;
    Point At(const Point& p) const
    {
        const auto a = [&](int k) { return p.x * m[0][k] + p.y * m[1][k] + p.z * m[2][k] + m[3][k]; };
        return { a(0), a(1), a(2) };
    }
};
struct Drawn
{
    uint32_t shape; // where in the set
    bool solid, placed; // placed: by the program, else its corners say where it is
    Matrix at;
    uint32_t number = 0, model = 0; // the shape's in the set, and which of the set's models draws it
};
inline std::vector<Drawn> DrawnShapes(std::span<const uint8_t> d)
{
    const uint32_t models = Read<uint32_t>(d, 0x38), shapes = Read<uint32_t>(d, 0x3C), count = Read<uint16_t>(d, 0x18);
    struct State
    {
        size_t at;
        bool tested = false, noDepth = false, moving = false; // moving: by numbers the game gives it as it runs
        Matrix now{};
        std::vector<std::pair<Matrix, bool>> kept{};
    };
    std::vector<Drawn> out;
    for (uint32_t i = 0; i < Read<uint16_t>(d, 0x16); i++)
    {
        const uint32_t start = Read<uint32_t>(d, models + i * 0x28 + 0x18);
        const std::map<size_t, mods::Step> steps = start ? mods::ReadProgram(d, start) : std::map<size_t, mods::Step>();
        std::set<std::tuple<size_t, bool, bool, size_t>> been;
        const size_t first = out.size();
        std::vector<State> todo;
        if (!steps.empty())
            todo.push_back({ start });
        while (!todo.empty())
        {
            State s = std::move(todo.back());
            todo.pop_back();
            while (been.insert({ s.at, s.tested, s.noDepth, s.kept.size() }).second)
            {
                const auto it = steps.find(s.at);
                if (it == steps.end() || it->second.op == 0)
                    break;
                const mods::Step& step = it->second;
                const auto number = [&](int k) { return Read<float>(d, s.at + 1 + k * 4); };
                float(&m)[4][3] = s.now.m;
                const auto turn = [&](int a, int b) {
                    const float r = number(0) * 0.0174532925f, sn = std::sin(r), c = std::cos(r);
                    for (int k = 0; k < 3; k++)
                    {
                        const float x = m[a][k], y = m[b][k];
                        m[a][k] = c * x + sn * y, m[b][k] = c * y - sn * x;
                    }
                };
                switch (step.op)
                {
                case 0x04: case 0x05:
                    if (const uint32_t shape = step.value < count && !s.moving ? Read<uint32_t>(d, shapes + step.value * 4) : 0; shape && shape < d.size())
                    {
                        const Drawn one{ shape, !s.tested && !s.noDepth, s.now != Matrix(), s.now, step.value, i };
                        if (std::none_of(out.begin() + ptrdiff_t(first), out.end(), [&](const Drawn& o) { return o.shape == one.shape && o.solid == one.solid && o.at == one.at; }))
                            out.push_back(one);
                    }
                    break;
                case 0x1C: s.tested = (step.value & 0xFF) != 1; break;
                case 0x25: case 0x26: s.noDepth = step.op == 0x25; break;
                case 0x0C: s.kept.push_back({ s.now, s.moving }); break;
                case 0x0D:
                    if (!s.kept.empty())
                        std::tie(s.now, s.moving) = s.kept.back(), s.kept.pop_back();
                    break;
                case 0x10:
                {
                    Matrix to;
                    for (int r = 0; r < 4; r++)
                    {
                        const Point p{ number(r * 4), number(r * 4 + 1), number(r * 4 + 2) }, q = s.now.At(p);
                        to.m[r][0] = q.x - (r < 3 ? m[3][0] : 0), to.m[r][1] = q.y - (r < 3 ? m[3][1] : 0), to.m[r][2] = q.z - (r < 3 ? m[3][2] : 0);
                    }
                    s.now = to;
                    break;
                }
                case 0x11:
                {
                    const Point q = s.now.At({ number(0), number(1), number(2) });
                    m[3][0] = q.x, m[3][1] = q.y, m[3][2] = q.z;
                    break;
                }
                case 0x12:
                    for (int r = 0; r < 3; r++)
                        for (int k = 0; k < 3; k++)
                            m[r][k] *= number(r);
                    break;
                case 0x14: turn(1, 2); break;
                case 0x15: turn(2, 0); break;
                case 0x16: turn(0, 1); break;
                case 0x0F: case 0x13: case 0x44: case 0x45: case 0x46: case 0x48: case 0x49: case 0x4A: case 0x4B: s.moving = true; break;
                }
                for (const size_t to : step.to)
                    todo.push_back(s), todo.back().at = to;
                if (step.op == 8 || step.op == 9)
                    break;
                s.at = step.end;
            }
        }
    }
    return out;
}
// The course's first model set, as it is drawn. at: where the file names it (0x14: the one its mirrors show, 0x58: what is far away)
inline std::span<const uint8_t> CourseModels(std::span<const uint8_t> file, uint32_t at = 4)
{
    const uint32_t set = Read<uint32_t>(file, at);
    return set >= file.size() || file.size() - set < 0x70 || memcmp(file.data() + set, "MDLS", 4) ? std::span<const uint8_t>() : file.subspan(set);
}
inline std::vector<Triangle> SolidTriangles(std::span<const uint8_t> d)
{
    std::vector<Triangle> out;
    for (const Drawn& s : DrawnShapes(d))
        if (s.solid)
        {
            const size_t first = out.size();
            ShapeTriangles(d, s.shape, out);
            if (s.placed)
                for (size_t i = first; i < out.size(); i++)
                    for (Point& p : out[i].p)
                        p = s.at.At(p);
        }
    std::erase_if(out, [](const Triangle& t) { return !std::all_of(t.p, t.p + 3, [](const Point& p) { return std::fabs(p.x) < 5e4f && std::fabs(p.y) < 5e4f && std::fabs(p.z) < 5e4f; }); });
    return out;
}
}

// ground: the course's collision mesh, all of it: there the map is made, and a tile around it
inline RoofMap MakeRoofMap(std::span<const uint8_t> file, const std::vector<roofs::Triangle>& ground)
{
    using namespace roofs;
    constexpr int side = RoofMap::kSide, cells = side * side;
    constexpr float kLeast = 2.8f, kMost = 60; // over the ground: a car fits under it; higher than that it is the sky or a hill
    RoofMap m;
    const std::span<const uint8_t> models = CourseModels(file);
    const std::vector<Triangle> seen = models.empty() ? std::vector<Triangle>() : SolidTriangles(models);
    if (seen.empty() || ground.empty())
        return m;
    Point a{ 1e9f, 1e9f, 1e9f }, b{ -1e9f, -1e9f, -1e9f };
    for (const Triangle& t : ground)
        for (const Point& p : t.p)
            a = { std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z) }, b = { std::max(b.x, p.x), std::max(b.y, p.y), std::max(b.z, p.z) };
    m.x0 = std::floor(a.x) - side, m.z0 = std::floor(a.z) - side, m.low = a.y - 1;
    m.nx = int((b.x - m.x0) / side) + 2, m.nz = int((b.z - m.z0) / side) + 2;
    if (!(a.x < b.x) || m.nx > 2048 || m.nz > 2048)
        return RoofMap();
    m.tiles.assign(size_t(m.nx) * m.nz, 0);
    // the tiles the ground is in, and those next to them
    std::vector<uint32_t> numbers(m.tiles.size());
    uint32_t count = 0;
    for (const Triangle& t : ground)
    {
        const auto [x1, x2] = std::minmax({ t.p[0].x, t.p[1].x, t.p[2].x });
        const auto [z1, z2] = std::minmax({ t.p[0].z, t.p[1].z, t.p[2].z });
        for (int z = std::max(int((z1 - m.z0) / side) - 1, 0); z <= std::min(int((z2 - m.z0) / side) + 1, m.nz - 1); z++)
            for (int x = std::max(int((x1 - m.x0) / side) - 1, 0); x <= std::min(int((x2 - m.x0) / side) + 1, m.nx - 1); x++)
                if (uint32_t& n = numbers[size_t(z) * m.nx + x]; !n)
                    n = ++count;
    }
    std::vector<float> low(size_t(count) * cells, 1e9f), top(size_t(count) * cells, -1e9f);
    // each cell whose middle a triangle covers, and its height there
    const auto cover = [&](const Triangle& t, auto&& each) {
        const Point &p = t.p[0], &q = t.p[1], &r = t.p[2];
        const float turn = (q.z - r.z) * (p.x - r.x) + (r.x - q.x) * (p.z - r.z);
        if (std::fabs(turn) < 1e-5f)
            return; // (upright)
        const int x1 = std::max(int(std::ceil(std::min({ p.x, q.x, r.x }) - m.x0 - .5f)), 0), x2 = std::min(int(std::floor(std::max({ p.x, q.x, r.x }) - m.x0 - .5f)), m.nx * side - 1);
        const int z1 = std::max(int(std::ceil(std::min({ p.z, q.z, r.z }) - m.z0 - .5f)), 0), z2 = std::min(int(std::floor(std::max({ p.z, q.z, r.z }) - m.z0 - .5f)), m.nz * side - 1);
        for (int z = z1; z <= z2; z++)
            for (int x = x1; x <= x2; x++)
            {
                const uint32_t n = numbers[size_t(z / side) * m.nx + x / side];
                if (!n)
                {
                    x |= side - 1; // (on to the next tile)
                    continue;
                }
                const float gx = m.x0 + x + .5f - r.x, gz = m.z0 + z + .5f - r.z;
                const float u = ((q.z - r.z) * gx + (r.x - q.x) * gz) / turn, v = ((r.z - p.z) * gx + (p.x - r.x) * gz) / turn;
                if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f)
                    each((size_t(n - 1) * side + z % side) * side + x % side, u * p.y + v * q.y + (1 - u - v) * r.y);
            }
    };
    for (const std::vector<Triangle>* all : { &ground, &seen })
        for (const Triangle& t : *all)
            cover(t, [&](size_t i, float y) { low[i] = std::min(low[i], y); });
    for (const Triangle& t : seen)
        cover(t, [&](size_t i, float y) { if (y < low[i] + kMost) top[i] = std::max(top[i], y); });
    // Gaps of a metre between its pieces are closed, and what is no more than two metres wide (a cable, a banner, a sign) keeps no rain off
    const auto at = [&](const std::vector<float>& from, int x, int z) {
        if (x < 0 || z < 0 || x >= m.nx * side || z >= m.nz * side)
            return -1e9f;
        const uint32_t n = numbers[size_t(z / side) * m.nx + x / side];
        return n ? from[(size_t(n - 1) * side + z % side) * side + x % side] : -1e9f;
    };
    for (size_t i = 0; i < top.size(); i++)
        if (top[i] < low[i] + kLeast)
            top[i] = -1e9f;
    const auto pass = [&](bool grow) {
        std::vector<float> next = top;
        for (int tz = 0; tz < m.nz; tz++)
            for (int tx = 0; tx < m.nx; tx++)
                if (const uint32_t n = numbers[size_t(tz) * m.nx + tx])
                    for (int c = 0; c < cells; c++)
                    {
                        const int x = tx * side + c % side, z = tz * side + c / side;
                        float& to = next[size_t(n - 1) * cells + c];
                        if (grow == (to > -1e8f))
                            continue;
                        for (int k = 0; k < 9; k++)
                            if (const float v = at(top, x + k % 3 - 1, z + k / 3 - 1); grow ? v > to : v < -1e8f)
                                to = v;
                    }
        top.swap(next);
    };
    pass(true), pass(false), pass(false), pass(true);
    // Walls. Where a roof over the ground ends and the ground does too, a tunnel has its side: what is up to twelve metres beyond keeps
    // out what the wind would blow in, and the strip along it, up to four metres wide, where the vault is too low for a roof, is under it
    std::vector<uint8_t> floor(top.size());
    for (const Triangle& t : ground)
        cover(t, [&](size_t i, float) { floor[i] = 1; });
    std::vector<uint8_t> wall(top.size());
    {
        struct Cell { int x, z; float y; };
        const auto index = [&](int x, int z) -> ptrdiff_t {
            if (x < 0 || z < 0 || x >= m.nx * side || z >= m.nz * side)
                return -1;
            const uint32_t n = numbers[size_t(z / side) * m.nx + x / side];
            return n ? ptrdiff_t((size_t(n - 1) * side + z % side) * side + x % side) : -1;
        };
        const auto round = [&](std::vector<Cell>& now, auto&& take) { // to the cells next to them that take() takes
            std::vector<Cell> next;
            for (const Cell& c : now)
                for (int k = 0; k < 9; k++)
                    if (const ptrdiff_t i = index(c.x + k % 3 - 1, c.z + k / 3 - 1); i >= 0 && take(size_t(i)))
                        next.push_back({ c.x + k % 3 - 1, c.z + k / 3 - 1, c.y });
            now.swap(next);
        };
        std::vector<Cell> edge, walls, strip;
        for (int tz = 0; tz < m.nz; tz++)
            for (int tx = 0; tx < m.nx; tx++)
                if (const uint32_t n = numbers[size_t(tz) * m.nx + tx])
                    for (int c = 0; c < cells; c++)
                        if (const size_t i = size_t(n - 1) * cells + c; top[i] > -1e8f && floor[i])
                            edge.push_back({ tx * side + c % side, tz * side + c / side, top[i] });
        std::vector<uint8_t> been(top.size());
        std::vector<Cell> over = edge;
        for (int step = 0; step < 4; step++) // (a roof may reach past the ground's end)
        {
            round(over, [&](size_t i) { return top[i] > -1e8f && !floor[i] && !been[i] && (been[i] = 1); });
            edge.insert(edge.end(), over.begin(), over.end());
        }
        for (int step = 0; step < 4; step++) // from the roofs over the strips
        {
            round(edge, [&](size_t i) { return top[i] < -1e8f && !been[i] && (been[i] = 1); });
            for (const Cell& c : edge)
                if (const size_t i = size_t(index(c.x, c.z)); !floor[i] && !wall[i])
                    wall[i] = 1, walls.push_back(c);
        }
        std::vector<Cell> outer = walls, inner = walls;
        for (int step = 0; step < 12; step++)
        {
            round(outer, [&](size_t i) { return top[i] < -1e8f && !floor[i] && !wall[i] && (wall[i] = 1); });
        }
        std::fill(been.begin(), been.end(), uint8_t(0));
        for (int step = 0; step < 4; step++) // back over the strips
        {
            round(inner, [&](size_t i) { return top[i] < -1e8f && floor[i] && !been[i] && (been[i] = 1); });
            for (const Cell& c : inner)
                for (int k = 0; k < 9; k++) // the wall at one side, a roof at the other, no more than four metres between
                {
                    int ways[2]{ 9, 9 };
                    float y = -1e9f;
                    for (int w = 0; w < 2 && k != 4; w++)
                        for (int s = 1; s <= 4; s++)
                            if (const ptrdiff_t i = index(c.x + (k % 3 - 1) * (w ? -s : s), c.z + (k / 3 - 1) * (w ? -s : s)); i >= 0 && (w ? top[i] > -1e8f : wall[i] != 0))
                            {
                                ways[w] = s, y = w ? top[i] : y;
                                break;
                            }
                    if (ways[0] + ways[1] <= 5)
                    {
                        strip.push_back({ c.x, c.z, y });
                        break;
                    }
                }
        }
        for (const Cell& c : strip)
            top[size_t(index(c.x, c.z))] = c.y;
        for (int step = 0; step < 2; step++) // (the wall itself, two metres of it, is under the roof: a drop's middle may be in it)
        {
            std::vector<Cell> in;
            for (const Cell& c : walls)
                if (const size_t i = size_t(index(c.x, c.z)); top[i] < -1e8f)
                    for (int k = 0; k < 9; k++)
                        if (const float v = at(top, c.x + k % 3 - 1, c.z + k / 3 - 1); v > -1e8f)
                        {
                            in.push_back({ c.x, c.z, v });
                            break;
                        }
            for (const Cell& c : in)
                top[size_t(index(c.x, c.z))] = c.y;
        }
    }
    uint32_t kept = 0;
    for (size_t i = 0; i < numbers.size(); i++)
        if (const uint32_t n = numbers[i])
        {
            const float* from = &top[size_t(n - 1) * cells];
            const uint8_t* beside = &wall[size_t(n - 1) * cells];
            if (std::all_of(from, from + cells, [](float v) { return v < -1e8f; }) && std::all_of(beside, beside + cells, [](uint8_t v) { return !v; }))
                continue;
            m.tiles[i] = ++kept;
            for (int c = 0; c < cells; c++)
                m.tops.push_back(from[c] < -1e8f ? uint16_t(beside[c] ? RoofMap::kWall : 0) : uint16_t(std::clamp((from[c] - m.low) / RoofMap::kStep, 2.0f, 65535.0f)));
        }
    return m;
}
}
