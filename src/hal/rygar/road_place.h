#pragma once
// Where each triangle of a course's collision mesh lies on the lap and what it is, for the weather: its middle, how far round
// the lap that is (against the line through the checkpoints), whether it is road, and whether it is one of the listed roofed
// stretches (what the first way kept dry; since then roofs.h says). Worked out from
// the mesh once a course. Adapted from storm-module.py of the PS2 mod "Gran Turismo 4 Rygar Edition", by its author's permission.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "game/include/rygar_weather.h"
#include "hal/rygar/road_map.h"
#include "hal/rygar/weather_data.h"

namespace hal::rygar
{
struct RoadPlace
{
    float x, y, z, along; // along: 0..1
    uint8_t surface, road, roofed;
};
struct RoadPlaces
{
    uint32_t course = 0; // the mesh and its checkpoints (a course driven the other way round has the same mesh)
    float lap = 0;       // metres
    std::vector<RoadPlace> places; // one a triangle
};

inline RoadPlaces MakeRoadPlaces(const RoadMesh& m)
{
    RoadPlaces out;
    if (!m.triangleCount || m.checkpointCount < 2)
        return out;
    out.course = RoadMeshHash(m.triangles, m.triangleCount);
    for (int i = 0; i < m.checkpointCount * 10; i++)
    {
        uint32_t w;
        memcpy(&w, m.checkpoints + i * 4, 4);
        out.course = (out.course ^ w) * 16777619u;
    }
    struct Post
    {
        double x, y, z, along;
    };
    std::vector<Post> line(size_t(m.checkpointCount));
    for (int i = 0; i < m.checkpointCount; i++)
    {
        float f[10];
        memcpy(f, m.checkpoints + i * 40, 40);
        line[i] = { f[3], f[4], f[5], f[9] };
    }
    std::stable_sort(line.begin(), line.end(), [](const Post& a, const Post& b) { return a.along < b.along; });
    const double lap = line.back().along;
    if (!(lap > 0) || !std::isfinite(lap))
        return out;
    out.places.resize(size_t(m.triangleCount));
    for (int i = 0; i < m.triangleCount; i++)
    {
        uint16_t v[3];
        memcpy(v, m.triangles + i * 12, 6);
        double p[3] = {};
        for (const uint16_t k : v)
            for (int a = 0; k < m.vertexCount && a < 3; a++)
                p[a] += m.vertices[k * 4 + a] / 3.0;
        const uint8_t surface = m.triangles[i * 12 + 6] & 31;
        out.places[i] = { float(p[0]), float(p[1]), float(p[2]), 0, surface, uint8_t(rygar_weather_road(surface)), 0 };
    }
    // The checkpoints' heights follow the road on some courses and are 0 on others. Where they do they tell a bridge from the
    // road under it
    std::vector<double> gaps;
    for (const Post& c : line)
    {
        double reach = 225, gap = 1e30, best = 1e30, other = 0;
        for (const RoadPlace& t : out.places)
            if (t.road)
            {
                const double d = (t.x - c.x) * (t.x - c.x) + (t.z - c.z) * (t.z - c.z);
                if (d < reach)
                    gap = std::min(gap, std::abs(t.y - c.y));
                if (d < best)
                    best = d, other = std::abs(t.y - c.y);
            }
        gaps.push_back(gap < 1e30 ? gap : other);
    }
    std::nth_element(gaps.begin(), gaps.begin() + gaps.size() / 2, gaps.end());
    const double tall = gaps[gaps.size() / 2] < 2 ? 8 : 0;
    const int n = int(line.size());
    // The line has a way along at every post; from the last to the first it closes
    const auto along = [&](const RoadPlace& t) {
        const double x = t.x, y = t.y * tall, z = t.z;
        const auto to = [&](const Post& c) { return (c.x - x) * (c.x - x) + (c.y * tall - y) * (c.y * tall - y) + (c.z - z) * (c.z - z); };
        int k = 0;
        double best = 1e300, at = 0;
        for (int i = 0; i < n; i++)
            if (const double d = to(line[i]); d < best)
                best = d, k = i;
        best = 1e300;
        for (const int s : { (k + n - 1) % n, k })
        {
            const Post &a = line[s], &b = line[(s + 1) % n];
            const double dx = b.x - a.x, dy = (b.y - a.y) * tall, dz = b.z - a.z;
            const double u = std::clamp(((x - a.x) * dx + (y - a.y * tall) * dy + (z - a.z) * dz) / std::max(dx * dx + dy * dy + dz * dz, 1e-9), 0.0, 1.0);
            const double ex = x - a.x - u * dx, ey = y - a.y * tall - u * dy, ez = z - a.z - u * dz, d = ex * ex + ey * ey + ez * ez;
            double step = b.along - a.along;
            if (step < 0)
                step += lap;
            if (d < best)
                best = d, at = a.along + u * step;
        }
        return std::fmod(at, lap);
    };
    for (RoadPlace& t : out.places)
    {
        const double metres = along(t);
        t.along = float(metres / lap);
        for (const RoofedRoad& r : kRoofedRoads)
            if (r.course == out.course && metres >= r.from && metres < r.to)
                t.roofed = RYGAR_ROOF_LISTED;
    }
    out.lap = float(lap);
    return out;
}
}
