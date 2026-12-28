// Soft shadows for the 3D cabins (cockpit_cabin.h), made once as a cabin is read: how enclosed each of its points is (short rays
// into the half round before it), kept as its normal's length. The light on a cabin's piece is so much a light times how far
// the normal turns to it, the normal as long as it is, and a base that does not go by the normal: so a corner, a footwell, a
// vent's inside or the crease round a radio comes out darker, in every cabin, with nothing for the renderer to do.
#include "cockpit_cabin.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>

#include "log.h"

namespace cabin
{
namespace
{
constexpr float kPi = 3.14159265f, kReach = 0.42f; // (metres: what is further off shades nothing, a cabin being closed all round)
constexpr int kRays = 48;
struct Tri { float a[3], e1[3], e2[3], n[3]; };
struct Box { float lo[3], hi[3]; uint32_t from, many; }; // many 0: two boxes, the next one and `from`
struct Tree
{
    std::vector<Tri> tris;
    std::vector<Box> boxes;
    uint32_t Make(uint32_t from, uint32_t many)
    {
        const uint32_t me = uint32_t(boxes.size());
        boxes.push_back({ { 1e9f, 1e9f, 1e9f }, { -1e9f, -1e9f, -1e9f }, from, many });
        float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f }; // (the middles')
        for (uint32_t i = from; i < from + many; i++)
            for (int c = 0; c < 3; c++)
            {
                const Tri& t = tris[i];
                const float p[3] = { t.a[c], t.a[c] + t.e1[c], t.a[c] + t.e2[c] };
                Box& b = boxes[me];
                b.lo[c] = std::min({ b.lo[c], p[0], p[1], p[2] }), b.hi[c] = std::max({ b.hi[c], p[0], p[1], p[2] });
                const float m = p[0] + p[1] + p[2];
                lo[c] = std::min(lo[c], m), hi[c] = std::max(hi[c], m);
            }
        if (many <= 4)
            return me;
        int axis = 0;
        for (int c = 1; c < 3; c++)
            if (hi[c] - lo[c] > hi[axis] - lo[axis])
                axis = c;
        const uint32_t half = many / 2;
        const auto mid = [axis](const Tri& t) { return 3 * t.a[axis] + t.e1[axis] + t.e2[axis]; };
        std::nth_element(tris.begin() + from, tris.begin() + from + half, tris.begin() + from + many, [&](const Tri& x, const Tri& y) { return mid(x) < mid(y); });
        Make(from, half);
        const uint32_t second = Make(from + half, many - half);
        boxes[me].from = second, boxes[me].many = 0;
        return me;
    }
    // how far the first thing on the way is (kReach: nothing), and whether it is met from behind
    float Hit(const float* o, const float* d, bool& behind) const
    {
        float best = kReach;
        behind = false;
        const float inv[3] = { 1 / (std::fabs(d[0]) > 1e-9f ? d[0] : 1e-9f), 1 / (std::fabs(d[1]) > 1e-9f ? d[1] : 1e-9f), 1 / (std::fabs(d[2]) > 1e-9f ? d[2] : 1e-9f) };
        uint32_t stack[64];
        int n = 0;
        stack[n++] = 0;
        while (n)
        {
            const uint32_t at = stack[--n];
            const Box& b = boxes[at];
            float in = 0, out = best;
            for (int c = 0; c < 3; c++)
            {
                const float p = (b.lo[c] - o[c]) * inv[c], q = (b.hi[c] - o[c]) * inv[c];
                in = std::max(in, std::min(p, q)), out = std::min(out, std::max(p, q));
            }
            if (in > out)
                continue;
            if (!b.many)
            {
                stack[n++] = b.from, stack[n++] = at + 1;
                continue;
            }
            for (uint32_t i = b.from; i < b.from + b.many; i++)
            {
                const Tri& t = tris[i];
                const float p[3] = { d[1] * t.e2[2] - d[2] * t.e2[1], d[2] * t.e2[0] - d[0] * t.e2[2], d[0] * t.e2[1] - d[1] * t.e2[0] };
                const float det = t.e1[0] * p[0] + t.e1[1] * p[1] + t.e1[2] * p[2];
                if (std::fabs(det) < 1e-12f)
                    continue;
                const float s[3] = { o[0] - t.a[0], o[1] - t.a[1], o[2] - t.a[2] };
                const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
                if (u < 0 || u > 1)
                    continue;
                const float q[3] = { s[1] * t.e1[2] - s[2] * t.e1[1], s[2] * t.e1[0] - s[0] * t.e1[2], s[0] * t.e1[1] - s[1] * t.e1[0] };
                const float v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
                if (v < 0 || u + v > 1)
                    continue;
                const float w = (t.e2[0] * q[0] + t.e2[1] * q[1] + t.e2[2] * q[2]) / det;
                if (w > 0.0005f && w < best)
                    best = w, behind = d[0] * t.n[0] + d[1] * t.n[1] + d[2] * t.n[2] > 0;
            }
        }
        return best;
    }
};
}

void Shade(Cabin& c)
{
    static const bool off = getenv("GT4_CABIN_SHADE") && !atoi(getenv("GT4_CABIN_SHADE"));
    if (off)
        return;
    const ULONGLONG t0 = GetTickCount64();
    // (what turns or moves by itself, the wheel and the lever, shades itself alone)
    const auto group = [&](size_t i) { return c.live[i].wheel ? 1 : c.live[i].lever ? 2 : 0; };
    const auto solid = [&](size_t i) {
        const ownwheel::Piece& p = c.model.pieces[i];
        return !p.blend && !p.cut && !c.live[i].glow && c.live[i].kind == Live::kAlways;
    };
    Tree tree[3];
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (solid(i))
        {
            const ownwheel::Piece& p = c.model.pieces[i];
            for (size_t k = 0; k + 2 < p.indices.size(); k += 3)
            {
                const auto &x = p.vertices[p.indices[k]], &y = p.vertices[p.indices[k + 1]], &z = p.vertices[p.indices[k + 2]];
                Tri t;
                for (int q = 0; q < 3; q++)
                    t.a[q] = x.p[q], t.e1[q] = y.p[q] - x.p[q], t.e2[q] = z.p[q] - x.p[q], t.n[q] = x.n[q] + y.n[q] + z.n[q];
                tree[group(i)].tris.push_back(t);
            }
        }
    for (Tree& t : tree)
        if (!t.tris.empty())
            t.boxes.reserve(t.tris.size()), t.Make(0, uint32_t(t.tris.size()));
    // rays spread evenly over the half round, more of them straight ahead (each worth the same)
    float ray[kRays][3];
    for (int k = 0; k < kRays; k++)
    {
        const float u = (float(k) + 0.5f) / kRays, r = std::sqrt(u), a = float(k) * 2.39996323f;
        ray[k][0] = r * std::cos(a), ray[k][1] = r * std::sin(a), ray[k][2] = std::sqrt(1 - u);
    }
    std::atomic<size_t> next{ 0 };
    const auto work = [&] {
        std::vector<float> open;
        for (size_t i; (i = next++) < c.model.pieces.size();)
        {
            ownwheel::Piece& p = c.model.pieces[i];
            const Tree& t = tree[group(i)];
            if (p.flat || p.blend || t.tris.empty())
                continue;
            open.assign(p.vertices.size(), -1.0f); // (-1: inside something, no telling)
            for (size_t v = 0; v < p.vertices.size(); v++)
            {
                const ownwheel::Vertex& x = p.vertices[v];
                const float l = std::sqrt(x.n[0] * x.n[0] + x.n[1] * x.n[1] + x.n[2] * x.n[2]);
                if (l < 1e-6f)
                    continue;
                const float n[3] = { x.n[0] / l, x.n[1] / l, x.n[2] / l }, s = n[2] < 0 ? -1.0f : 1.0f, a = -1 / (s + n[2]), b = n[0] * n[1] * a;
                const float tx[3] = { 1 + s * n[0] * n[0] * a, s * b, -s * n[0] }, ty[3] = { b, s + n[1] * n[1] * a, -n[1] };
                const float o[3] = { x.p[0] + n[0] * 0.003f, x.p[1] + n[1] * 0.003f, x.p[2] + n[2] * 0.003f };
                float shut = 0;
                int inside = 0;
                for (const auto& r : ray)
                {
                    const float d[3] = { tx[0] * r[0] + ty[0] * r[1] + n[0] * r[2], tx[1] * r[0] + ty[1] * r[1] + n[1] * r[2], tx[2] * r[0] + ty[2] * r[1] + n[2] * r[2] };
                    bool behind;
                    const float far_ = t.Hit(o, d, behind), near_ = 1 - far_ / kReach;
                    shut += near_ * near_ * (3 - 2 * near_) , inside += behind && far_ < 0.06f;
                }
                if (inside < kRays / 2)
                    open[v] = 1 - shut / kRays;
            }
            // a point inside another thing (a panel run into the dash) goes by its neighbours, so no dark streak runs from it
            for (int pass = 0; pass < 3; pass++)
                for (size_t k = 0; k + 2 < p.indices.size(); k += 3)
                    for (int q = 0; q < 3; q++)
                        if (float& me = open[p.indices[k + size_t(q)]]; me < 0)
                            me = std::max(open[p.indices[k + size_t((q + 1) % 3)]], open[p.indices[k + size_t((q + 2) % 3)]]);
            for (size_t v = 0; v < p.vertices.size(); v++)
            {
                const float f = open[v] < 0 ? 0.8f : 0.22f + 0.88f * std::pow(open[v], 1.35f); // (the open parts a little lighter than before)
                for (float& q : p.vertices[v].n)
                    q *= f;
            }
        }
    };
    std::vector<std::thread> more;
    for (int k = 0; k < 3; k++)
        more.emplace_back(work);
    work();
    for (std::thread& t : more)
        t.join();
    Log("cabin: %s: shaded in %llu ms", c.name.c_str(), GetTickCount64() - t0);
}
}
