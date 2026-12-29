#pragma once
// What the weather's ground (src/game/include/rygar_climate.h) has to know of a place on the course's collision mesh: how far round the
// lap it is, how far beside the racing line and how level. Worked out for the corners of each triangle once a course; between them the
// tyres (gt4_rygar_weather_place) and the picture (GroundVS in src/host/envlight_hlsl.h) take the same straight lines.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "hal/rygar/road_place.h"

namespace hal::rygar
{
struct GroundCorner
{
    float along = 0, aside = kNoLine; // of the lap (it may lie a little past 0 or 1, so that a triangle over the line is whole); metres
    float slopeX = 0, slopeZ = 0;     // the ground's upward normal, smooth over the triangles that meet there
    static constexpr float kNoLine = 99;
};
using LinePoints = std::vector<std::array<float, 3>>; // x, y (its height is rough) and z

struct GroundMap
{
    std::vector<GroundCorner> corners;         // three a triangle
    std::vector<std::array<float, 2>> lapAt;   // where the lap is, evenly along it: x, z

    // Between a triangle's corners. False: it has no area seen from above
    bool At(const std::vector<float>& vertices, const std::vector<uint32_t>& indices, size_t triangle, float x, float z, float& along, float& aside, float& up) const
    {
        const size_t i = triangle * 3;
        if (i + 2 >= corners.size() || i + 2 >= indices.size())
            return false;
        const float *a = &vertices[indices[i] * 3], *b = &vertices[indices[i + 1] * 3], *c = &vertices[indices[i + 2] * 3];
        const float den = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
        if (std::abs(den) < 1e-6f)
            return false;
        float u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / den, v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / den;
        u = std::clamp(u, -.1f, 1.1f), v = std::clamp(v, -.1f, 1.1f);
        const float w = 1 - u - v;
        const auto between = [&](float GroundCorner::*what) { return corners[i].*what * u + corners[i + 1].*what * v + corners[i + 2].*what * w; };
        const float sx = between(&GroundCorner::slopeX), sz = between(&GroundCorner::slopeZ);
        along = between(&GroundCorner::along), aside = between(&GroundCorner::aside), up = std::sqrt(std::max(1 - sx * sx - sz * sz, 0.0f));
        return true;
    }
};

namespace ground_map
{
struct V3
{
    float x, y, z;
    V3 operator-(const V3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    float Length() const { return std::sqrt(x * x + y * y + z * z); }
};
// Which way is up on the ground at each corner: that of the triangles that meet there together, but for a sharp edge
inline void Slopes(const RoadPlaces& places, const std::vector<float>& vertices, const std::vector<uint32_t>& indices, std::vector<GroundCorner>& corners)
{
    const auto at = [&](size_t i) { const float* v = &vertices[indices[i] * 3]; return V3{ v[0], v[1], v[2] }; };
    const auto key = [&](size_t i) {
        const V3 v = at(i);
        const auto part = [](float f) { return uint64_t(int64_t(std::lround(f * 50)) & 0x1FFFFF); }; // (2 cm)
        return part(v.x) << 42 | part(v.y) << 21 | part(v.z);
    };
    std::unordered_map<uint64_t, V3> all[2]; // the road's, the rest's
    std::vector<V3> own(corners.size() / 3);
    for (size_t t = 0; t < own.size(); t++)
    {
        const V3 a = at(t * 3), b = at(t * 3 + 1) - a, c = at(t * 3 + 2) - a;
        V3 up{ b.y * c.z - b.z * c.y, b.z * c.x - b.x * c.z, b.x * c.y - b.y * c.x }; // (as long as it is large)
        if (up.y < 0)
            up = { -up.x, -up.y, -up.z };
        own[t] = up;
        for (size_t k = 0; k < 3; k++)
        {
            V3& sum = all[places.places[t].road ? 0 : 1][key(t * 3 + k)];
            sum = { sum.x + up.x, sum.y + up.y, sum.z + up.z };
        }
    }
    for (size_t i = 0; i < corners.size(); i++)
    {
        const V3& mine = own[i / 3];
        V3 up = all[places.places[i / 3].road ? 0 : 1][key(i)];
        const float a = up.Length(), b = mine.Length();
        if (a < 1e-9f || up.x * mine.x + up.y * mine.y + up.z * mine.z < .85f * a * b)
            up = mine;
        const float l = std::max(up.Length(), 1e-9f);
        corners[i].slopeX = up.x / l, corners[i].slopeZ = up.z / l;
    }
}
}

inline GroundMap MakeGroundMap(const RoadPlaces& places, const std::vector<float>& vertices, const std::vector<uint32_t>& indices, const LinePoints& line, int stretches)
{
    GroundMap out;
    const size_t n = std::min(places.places.size() * 3, indices.size() / 3 * 3);
    out.corners.resize(n);
    ground_map::Slopes(places, vertices, indices, out.corners);
    if (!(places.lap > 0))
        return out;
    const auto wrap = [](float a) { return a - std::floor(a + .5f); }; // -.5 to .5
    // the racing line's points by their way along; between two of them it is straight
    struct Point
    {
        float along, x, z;
    };
    std::vector<Point> points;
    for (const auto& p : line)
        points.push_back({ float(places.course_line.At(p[0], p[1], p[2]) / places.lap), p[0], p[2] });
    std::sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.along < b.along; });
    const auto after = [&](float along) { return size_t(std::lower_bound(points.begin(), points.end(), along - std::floor(along), [](const Point& p, float a) { return p.along < a; }) - points.begin()); };
    const auto aside = [&](float along, float x, float z) {
        constexpr int kEither = 12;
        const int count = int(points.size());
        if (count < 2 * kEither + 2)
            return GroundCorner::kNoLine;
        const int middle = int(after(along));
        float best = 1e30f, side = GroundCorner::kNoLine;
        for (int k = -kEither; k < kEither; k++)
        {
            const Point &a = points[size_t((middle + k + count) % count)], &b = points[size_t((middle + k + 1 + count) % count)];
            const float dx = b.x - a.x, dz = b.z - a.z, square = dx * dx + dz * dz;
            if (!(square > 1e-4f) || square > 900)
                continue;
            const float u = std::clamp(((x - a.x) * dx + (z - a.z) * dz) / square, 0.0f, 1.0f), ex = x - a.x - u * dx, ez = z - a.z - u * dz, d = ex * ex + ez * ez;
            if (d < best)
                best = d, side = std::sqrt(d) * (dx * ez - dz * ex < 0 ? -1.0f : 1.0f);
        }
        return std::clamp(side, -GroundCorner::kNoLine, GroundCorner::kNoLine);
    };
    std::vector<float> known(vertices.size() / 3, -1); // (a corner's way along, once for all the triangles that meet there)
    for (size_t i = 0; i < n; i++)
    {
        const RoadPlace& p = places.places[i / 3];
        GroundCorner& c = out.corners[i];
        c.along = p.along;
        if (!p.road)
            continue;
        const uint32_t k = indices[i];
        const float *v = &vertices[k * 3], dx = v[0] - p.x, dz = v[2] - p.z;
        if (known[k] < 0)
            known[k] = float(places.course_line.At(v[0], v[1], v[2]) / places.lap);
        const float off = wrap(known[k] - p.along);
        if (std::abs(off) * places.lap < 1.5f * std::sqrt(dx * dx + dz * dz) + 10) // (else another part of the course is nearer to it)
            c.along += off;
        c.aside = aside(c.along, v[0], v[2]);
    }
    for (int i = 0; i < stretches; i++)
    {
        const float along = (float(i) + .5f) / float(stretches);
        if (points.size() > 1)
        {
            const Point& p = points[after(along) % points.size()];
            out.lapAt.push_back({ p.x, p.z });
        }
        else
        {
            const auto at = places.course_line.Place(double(along) * places.lap);
            out.lapAt.push_back({ float(at[0]), float(at[1]) });
        }
    }
    return out;
}
}
