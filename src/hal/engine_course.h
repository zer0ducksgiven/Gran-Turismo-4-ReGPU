#pragma once
// What stands about a car on the course, for the sound of its engine: how far the walls beside it are, how shut in it is, and
// whether there is a roof over it. From the course as it is drawn: its upright solid parts (walls, buildings, stands, rock; trees
// and fences are none), a metre at a time from above, and the map of its roofs (rygar/roofs.h).
#include "hal/rygar/roofs.h"

namespace hal
{
struct EngineAround
{
    float left = 0, right = 0;             // how much of the sound a wall on that side gives back, 0 none .. 1
    float leftAway = 40, rightAway = 40;   // how far it is, m
    float roof = 0;                        // 0 the open sky .. 1 well inside a tunnel
    float shut = 0;                        // 0 open country .. 1 walls all about
};

// What stands about the player's car (engine_roofs.cpp): y is the road's, and it points along (fx, fz). Open country until the map is made
EngineAround Around(float x, float y, float z, float fx, float fz);

class EngineCourse
{
    static constexpr int kSide = 16;
    static constexpr float kFar = 40; // m: what is farther is the late echo's
    struct Span { float low = 1e9f, high = -1e9f; }; // of what stands on a metre
    rygar::RoofMap roofs;
    float x0 = 0, z0 = 0;
    int nx = 0, nz = 0;
    std::vector<uint32_t> tiles;
    std::vector<Span> cells;

    const Span* At(float x, float z) const
    {
        const int cx = int(std::floor(x - x0)), cz = int(std::floor(z - z0));
        if (cx < 0 || cz < 0 || cx >= nx * kSide || cz >= nz * kSide)
            return nullptr;
        const uint32_t t = tiles[size_t(cz / kSide) * nx + cx / kSide];
        return t ? &cells[(size_t(t - 1) * kSide + cz % kSide) * kSide + cx % kSide] : nullptr;
    }
    // What gives back most that way: how far it is, and how much it gives by its height over the road (a rail little, a building all).
    // The sound goes over a kerb or a rail to what is behind it, and under a roof every wall goes up to that
    std::pair<float, float> Wall(float x, float y, float z, float dx, float dz, float roof) const
    {
        float away = kFar, much = 0;
        for (float d = 1; d < kFar && much < 1; d += .7f)
            if (const Span* s = At(x + dx * d, z + dz * d); s && s->low < y + 1.5f && s->high > y + .6f)
                if (const float is = std::max(std::clamp((s->high - y) / 3, .25f, 1.0f), roof); is * (2 + away) > much * (2 + d))
                    away = d, much = is;
        return { away, much };
    }

public:
    EngineCourse() = default;
    // file: the course's; ground: its collision mesh
    EngineCourse(std::span<const uint8_t> file, const std::vector<rygar::roofs::Triangle>& ground)
    {
        using namespace rygar::roofs;
        const std::span<const uint8_t> models = CourseModels(file);
        if (models.empty() || ground.empty())
            return;
        roofs = rygar::MakeRoofMap(file, ground);
        Point a{ 1e9f, 0, 1e9f }, b{ -1e9f, 0, -1e9f };
        for (const Triangle& t : ground)
            for (const Point& p : t.p)
                a.x = std::min(a.x, p.x), a.z = std::min(a.z, p.z), b.x = std::max(b.x, p.x), b.z = std::max(b.z, p.z);
        constexpr int kMore = 3; // tiles beside the ground that count
        x0 = std::floor(a.x) - kMore * kSide, z0 = std::floor(a.z) - kMore * kSide;
        nx = int((b.x - x0) / kSide) + kMore + 1, nz = int((b.z - z0) / kSide) + kMore + 1;
        if (!(a.x < b.x) || nx > 2048 || nz > 2048)
        {
            nx = nz = 0;
            return;
        }
        tiles.assign(size_t(nx) * nz, 0);
        uint32_t count = 0;
        for (const Triangle& t : ground)
        {
            const auto [x1, x2] = std::minmax({ t.p[0].x, t.p[1].x, t.p[2].x });
            const auto [z1, z2] = std::minmax({ t.p[0].z, t.p[1].z, t.p[2].z });
            for (int z = std::max(int((z1 - z0) / kSide) - kMore, 0); z <= std::min(int((z2 - z0) / kSide) + kMore, nz - 1); z++)
                for (int x = std::max(int((x1 - x0) / kSide) - kMore, 0); x <= std::min(int((x2 - x0) / kSide) + kMore, nx - 1); x++)
                    if (uint32_t& n = tiles[size_t(z) * nx + x]; !n)
                        n = ++count;
        }
        cells.assign(size_t(count) * kSide * kSide, {});
        for (const Triangle& t : SolidTriangles(models))
        {
            const Point &p = t.p[0], &q = t.p[1], &r = t.p[2];
            const float ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r.x - p.x, vy = r.y - p.y, vz = r.z - p.z;
            const float up = std::fabs(uz * vx - ux * vz), size = std::hypot(uy * vz - uz * vy, up, ux * vy - uy * vx);
            if (!(size > 1e-4f) || up > size * .5f) // (lies flatter than 60 degrees)
                continue;
            const int steps = std::clamp(int(std::sqrt(std::max(ux * ux + uy * uy + uz * uz, vx * vx + vy * vy + vz * vz)) / .7f) + 1, 1, 300);
            for (int i = 0; i <= steps; i++)
                for (int j = 0; i + j <= steps; j++)
                {
                    const float u = float(i) / float(steps), v = float(j) / float(steps), y = p.y + u * uy + v * vy;
                    if (const Span* s = At(p.x + u * ux + v * vx, p.z + u * uz + v * vz))
                    {
                        Span& to = const_cast<Span&>(*s);
                        to.low = std::min(to.low, y), to.high = std::max(to.high, y);
                    }
                }
        }
    }
    bool Any() const { return !cells.empty(); }
    const rygar::RoofMap& Roofs() const { return roofs; }

    // A car at (x, y, z), y being the road's, that points along (fx, fz)
    EngineAround Look(float x, float y, float z, float fx, float fz) const
    {
        EngineAround a;
        if (!Any())
            return a;
        for (int k = -3; k <= 3; k++) // (so that a tunnel's mouth comes over it, and a sign across the road is nothing)
            a.roof += float(roofs.Under(x + fx * 4 * float(k), y, z + fz * 4 * float(k))) / 7;
        constexpr int kWays = 16;
        for (int k = 0; k < kWays; k++)
        {
            const float t = 6.2831853f * float(k) / kWays, s = std::sin(t), c = std::cos(t); // (t: from ahead round by the left)
            const auto [d, much] = Wall(x, y, z, fx * c + fz * s, fz * c - fx * s, a.roof);
            a.shut += much * std::clamp((kFar - d) / 30, 0.0f, 1.0f) / kWays;
            // a wall beside the car gives the sound back from where it is square to it: what is found a little before or behind counts less
            if (std::fabs(s) > .9f && much > 0)
            {
                const bool left = s > 0;
                const float away = d * std::fabs(s), is = much * (std::fabs(s) > .99f ? 1 : .7f);
                float &best = left ? a.left : a.right, &at = left ? a.leftAway : a.rightAway;
                if (best == 0 || is / (2 + away) > best / (2 + at))
                    best = is, at = away;
            }
        }
        return a;
    }
};
}
