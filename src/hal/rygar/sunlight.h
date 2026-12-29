#pragma once
// What stands between a place and the sun or the sky, for all that go by it: the sun's rays in the picture, the cars' own shadow and light
// (GT4 has both painted on the road for its own sun), and how much of the sky a place under a roof still sees, which tells a tunnel, that
// GT4 has painted dark, from a bridge, that only throws a shadow. The picture's own shadows are drawn from the same
// casters (src/host/castshadow.cpp).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <future>
#include <vector>

#include "hal/rygar/casters.h"
#include "hal/rygar/roofs.h"

namespace hal::rygar
{
// The casters as a tree of boxes, for a ray
class SunBlocks
{
public:
    void Make(const Casters& c)
    {
        m_casters = &c;
        m_nodes.clear(), m_order.clear();
        const uint32_t solid = uint32_t(c.solid.size() / 3), all = solid + uint32_t(c.leaves.size() / 3);
        if (!all)
            return;
        std::vector<Box> boxes(all);
        m_order.resize(all);
        for (uint32_t i = 0; i < all; i++)
        {
            m_order[i] = i;
            for (int k = 0; k < 3; k++)
                boxes[i].Take(Corner(i, k));
        }
        m_nodes.reserve(all);
        m_nodes.emplace_back();
        Split(boxes, 0, 0, all);
    }
    bool Any() const { return !m_nodes.empty(); }
    // Whether something is on the way. to: a unit vector. leaves: those count too, where their pictures are
    bool Blocked(const float from[3], const float to[3], bool leaves, float least = .05f, float most = 1e9f) const
    {
        if (m_nodes.empty())
            return false;
        float per[3];
        for (int a = 0; a < 3; a++)
            per[a] = 1 / (std::fabs(to[a]) < 1e-9f ? 1e-9f : to[a]);
        uint32_t todo[64];
        int n = 0;
        todo[n++] = 0;
        while (n)
        {
            const Node& at = m_nodes[todo[--n]];
            float in = least, out = most;
            for (int a = 0; a < 3; a++)
            {
                const float p = (at.box.low[a] - from[a]) * per[a], q = (at.box.high[a] - from[a]) * per[a];
                in = std::max(in, std::min(p, q)), out = std::min(out, std::max(p, q));
            }
            if (in > out)
                continue;
            if (!at.count)
            {
                if (n < 62)
                    todo[n++] = at.first, todo[n++] = at.first + 1;
                continue;
            }
            for (uint32_t i = at.first; i < at.first + at.count; i++)
                if (Hit(m_order[i], from, to, leaves, least, most))
                    return true;
        }
        return false;
    }

private:
    struct Box
    {
        float low[3]{ 1e9f, 1e9f, 1e9f }, high[3]{ -1e9f, -1e9f, -1e9f };
        void Take(const float* p)
        {
            for (int a = 0; a < 3; a++)
                low[a] = std::min(low[a], p[a]), high[a] = std::max(high[a], p[a]);
        }
    };
    struct Node
    {
        Box box;
        uint32_t first = 0, count = 0; // its triangles; none: the first of its two halves
    };
    const Casters* m_casters = nullptr;
    std::vector<Node> m_nodes;
    std::vector<uint32_t> m_order; // triangles: the solid ones, then the leaves

    const float* Corner(uint32_t triangle, int k) const
    {
        const uint32_t solid = uint32_t(m_casters->solid.size() / 3);
        return triangle < solid ? &m_casters->solid[size_t(triangle) * 3 + k].x : &m_casters->leaves[size_t(triangle - solid) * 3 + k].x;
    }
    void Split(const std::vector<Box>& boxes, uint32_t node, uint32_t from, uint32_t to, int deep = 0)
    {
        Box box, middles;
        for (uint32_t i = from; i < to; i++)
        {
            const Box& b = boxes[m_order[i]];
            box.Take(b.low), box.Take(b.high);
            const float middle[3] = { b.low[0] + b.high[0], b.low[1] + b.high[1], b.low[2] + b.high[2] };
            middles.Take(middle);
        }
        m_nodes[node].box = box, m_nodes[node].first = from, m_nodes[node].count = to - from;
        int a = 0;
        for (int k = 1; k < 3; k++)
            if (middles.high[k] - middles.low[k] > middles.high[a] - middles.low[a])
                a = k;
        if (to - from <= 6 || deep > 40 || !(middles.high[a] > middles.low[a]))
            return;
        const uint32_t half = from + (to - from) / 2;
        std::nth_element(m_order.begin() + from, m_order.begin() + half, m_order.begin() + to, [&](uint32_t p, uint32_t q) { return boxes[p].low[a] + boxes[p].high[a] < boxes[q].low[a] + boxes[q].high[a]; });
        const uint32_t first = uint32_t(m_nodes.size());
        m_nodes.emplace_back(), m_nodes.emplace_back();
        m_nodes[node].first = first, m_nodes[node].count = 0;
        Split(boxes, first, from, half, deep + 1), Split(boxes, first + 1, half, to, deep + 1);
    }
    bool Hit(uint32_t triangle, const float from[3], const float to[3], bool leaves, float least, float most) const
    {
        const uint32_t solid = uint32_t(m_casters->solid.size() / 3);
        if (triangle >= solid && !leaves)
            return false;
        const float *a = Corner(triangle, 0), *b = Corner(triangle, 1), *c = Corner(triangle, 2);
        const float e[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, f[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        const float p[3] = { to[1] * f[2] - to[2] * f[1], to[2] * f[0] - to[0] * f[2], to[0] * f[1] - to[1] * f[0] };
        const float turn = e[0] * p[0] + e[1] * p[1] + e[2] * p[2];
        if (std::fabs(turn) < 1e-9f)
            return false;
        const float s[3] = { from[0] - a[0], from[1] - a[1], from[2] - a[2] }, u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / turn;
        if (!(u >= 0 && u <= 1))
            return false;
        const float q[3] = { s[1] * e[2] - s[2] * e[1], s[2] * e[0] - s[0] * e[2], s[0] * e[1] - s[1] * e[0] }, v = (to[0] * q[0] + to[1] * q[1] + to[2] * q[2]) / turn;
        if (!(v >= 0 && u + v <= 1))
            return false;
        const float t = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) / turn;
        if (!(t > least && t < most))
            return false;
        if (triangle < solid)
            return true;
        const Casters::Leaf* l = &m_casters->leaves[size_t(triangle - solid) * 3];
        const auto part = [](float w) { const float k = (w - std::floor(w)) * Casters::kSide; return k > 0 && k < Casters::kSide ? size_t(k) : size_t(0); };
        const float w = 1 - u - v;
        return m_casters->pictures[(size_t(l->picture) * Casters::kSide + part(l[0].v * w + l[1].v * u + l[2].v * v)) * Casters::kSide + part(l[0].u * w + l[1].u * u + l[2].u * v)] > 114; // (castshadow.cpp's kAlphaCut)
    }
};

// How much of the sun is over the hills that are painted on the course's sky, which nothing else knows of: 0 behind them, 1 clear of them
inline float OverHills(const Casters& c, const float sun[3])
{
    if (c.hills.empty())
        return 1;
    const float way = (std::atan2(sun[0], sun[2]) / 6.2831853f + 1) * Casters::kHills - .5f, at = std::floor(way), part = way - at;
    const auto high = [&](float k) { return c.hills[size_t(int(k) + 2 * Casters::kHills) % Casters::kHills]; };
    const float hill = high(at) + (high(at + 1) - high(at)) * part, up = std::asin(std::clamp(sun[1], -1.0f, 1.0f));
    const float t = std::clamp((up - hill) / .021f, 0.0f, 1.0f); // (as wide as GT4's disc: it goes down behind the hill)
    return t * t * (3 - 2 * t);
}

// How much of the sun's disc is seen from a place, by rays to `rays` places on it. wide: how far apart they are at the least, radians
inline float SunSeen(const SunBlocks& blocks, const float from[3], const float sun[3], bool leaves, int rays, float wide)
{
    if (!blocks.Any())
        return 1;
    const float flat = std::hypot(sun[0], sun[2]), side[3] = { flat > 1e-4f ? sun[2] / flat : 1, 0, flat > 1e-4f ? -sun[0] / flat : 0 };
    const float up[3] = { sun[1] * side[2] - sun[2] * side[1], sun[2] * side[0] - sun[0] * side[2], sun[0] * side[1] - sun[1] * side[0] };
    int seen = 0;
    for (int k = 0; k < rays; k++)
    {
        const float r = wide * std::sqrt((k + .5f) / rays), a = k * 2.39996f, x = r * std::cos(a), y = r * std::sin(a);
        float to[3], l = 0;
        for (int i = 0; i < 3; i++)
            to[i] = sun[i] + side[i] * x + up[i] * y, l += to[i] * to[i];
        for (float& i : to)
            i /= std::sqrt(l);
        seen += !blocks.Blocked(from, to, leaves);
    }
    return float(seen) / rays;
}

// How much of the sky each place under a roof sees (RoofMap::open): by rays all over the half of a ball. ground: the collision mesh
inline void OpenUnder(RoofMap& m, const SunBlocks& blocks, const std::vector<roofs::Triangle>& ground)
{
    constexpr int side = RoofMap::kSide, cells = side * side, kRays = 48, kEach = 2; // (one place in four)
    m.open.assign(m.tops.size(), 0);
    if (!m.Any() || !blocks.Any())
        return;
    std::vector<float> floor(m.tops.size(), 1e9f);
    const auto index = [&](int x, int z) -> ptrdiff_t {
        if (x < 0 || z < 0 || x >= m.nx * side || z >= m.nz * side)
            return -1;
        const uint32_t t = m.tiles[size_t(z / side) * m.nx + x / side];
        return t ? ptrdiff_t((size_t(t - 1) * side + z % side) * side + x % side) : -1;
    };
    for (const roofs::Triangle& t : ground)
    {
        const roofs::Point &p = t.p[0], &q = t.p[1], &r = t.p[2];
        const float turn = (q.z - r.z) * (p.x - r.x) + (r.x - q.x) * (p.z - r.z);
        if (std::fabs(turn) < 1e-5f)
            continue;
        const int x1 = int(std::ceil(std::min({ p.x, q.x, r.x }) - m.x0 - .5f)), x2 = int(std::floor(std::max({ p.x, q.x, r.x }) - m.x0 - .5f));
        const int z1 = int(std::ceil(std::min({ p.z, q.z, r.z }) - m.z0 - .5f)), z2 = int(std::floor(std::max({ p.z, q.z, r.z }) - m.z0 - .5f));
        for (int z = z1; z <= z2; z++)
            for (int x = x1; x <= x2; x++)
                if (const ptrdiff_t i = index(x, z); i >= 0 && m.tops[size_t(i)] > RoofMap::kWall)
                {
                    const float gx = m.x0 + x + .5f - r.x, gz = m.z0 + z + .5f - r.z;
                    const float u = ((q.z - r.z) * gx + (r.x - q.x) * gz) / turn, v = ((r.z - p.z) * gx + (p.x - r.x) * gz) / turn;
                    if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f)
                        floor[size_t(i)] = std::min(floor[size_t(i)], u * p.y + v * q.y + (1 - u - v) * r.y);
                }
    }
    struct Place
    {
        int x, z;
        size_t at;
    };
    std::vector<Place> places;
    for (int tz = 0; tz < m.nz; tz++)
        for (int tx = 0; tx < m.nx; tx++)
            if (const uint32_t t = m.tiles[size_t(tz) * m.nx + tx])
                for (int c = 0; c < cells; c++)
                    if (const size_t i = size_t(t - 1) * cells + c; floor[i] < 1e8f)
                        if (const int x = tx * side + c % side, z = tz * side + c / side; x % kEach == 0 && z % kEach == 0)
                            places.push_back({ x, z, i });
    std::array<std::array<float, 3>, kRays> ways;
    for (int k = 0; k < kRays; k++)
    {
        const float y = (k + .5f) / kRays, flat = std::sqrt(1 - y * y), a = k * 2.39996f;
        ways[size_t(k)] = { flat * std::cos(a), y, flat * std::sin(a) };
    }
    std::vector<int16_t> seen(m.tops.size(), -1);
    const auto look = [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++)
        {
            const Place& p = places[i];
            const float eye[3] = { m.x0 + p.x + .5f, floor[p.at] + 1, m.z0 + p.z + .5f };
            int open = 0;
            for (const auto& way : ways)
                open += !blocks.Blocked(eye, way.data(), false);
            seen[p.at] = int16_t(open * 255 / kRays);
        }
    };
    constexpr size_t kThreads = 6;
    std::vector<std::future<void>> others;
    for (size_t k = 1; k < kThreads; k++)
        others.push_back(std::async(std::launch::async, look, places.size() * k / kThreads, places.size() * (k + 1) / kThreads));
    look(0, places.size() / kThreads);
    for (auto& o : others)
        o.get();
    // from those to all that are under the roof, as far as its walls
    for (int turn = 0; turn < 5; turn++)
    {
        std::vector<int16_t> next = seen;
        for (int tz = 0; tz < m.nz; tz++)
            for (int tx = 0; tx < m.nx; tx++)
                if (const uint32_t t = m.tiles[size_t(tz) * m.nx + tx])
                    for (int c = 0; c < cells; c++)
                        if (const size_t i = size_t(t - 1) * cells + c; m.tops[i] >= RoofMap::kWall && (turn < 1 || seen[i] < 0))
                        {
                            int sum = 0, n = 0;
                            for (int k = 0; k < 9; k++)
                                if (const ptrdiff_t j = index(tx * side + c % side + k % 3 - 1, tz * side + c / side + k / 3 - 1); j >= 0 && seen[size_t(j)] >= 0)
                                    sum += seen[size_t(j)], n++;
                            if (n)
                                next[i] = int16_t(sum / n);
                        }
        seen.swap(next);
    }
    for (size_t i = 0; i < seen.size(); i++)
        m.open[i] = uint8_t(seen[i] < 0 ? 255 : seen[i]);
}
}
