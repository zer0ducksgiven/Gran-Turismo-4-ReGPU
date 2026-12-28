#pragma once
// The road beside a course's racing line, measured on its collision mesh: from each point of the line outwards, as far as there is
// road under it without a gap.
#include "../game/include/ai_driver.h"
#include "../game/include/rygar_weather.h"
#include "rygar/road_map.h"

namespace hal
{
struct RoadUnder // finds the mesh's triangle under a point
{
    static constexpr double kCell = 12;
    const rygar::RoadMesh& m;
    std::unordered_map<int64_t, std::vector<int>> grid;

    explicit RoadUnder(const rygar::RoadMesh& mesh) : m(mesh)
    {
        for (int i = 0; i < m.triangleCount; i++)
        {
            const float* v[3];
            if (!Corners(i, v))
                continue;
            const auto cell = [](float a) { return int(std::floor(a / kCell)); };
            const auto [x0, x1] = std::minmax({ v[0][0], v[1][0], v[2][0] });
            const auto [z0, z1] = std::minmax({ v[0][2], v[1][2], v[2][2] });
            if (!(x1 - x0 < 2000) || !(z1 - z0 < 2000))
                continue;
            for (int x = cell(x0); x <= cell(x1); x++)
                for (int z = cell(z0); z <= cell(z1); z++)
                    grid[rygar::road::Cloud::Key(x, z)].push_back(i);
        }
    }
    bool Corners(int i, const float* (&v)[3]) const
    {
        uint16_t k[3];
        memcpy(k, m.triangles + i * 12, 6);
        for (int j = 0; j < 3; j++)
        {
            if (k[j] >= m.vertexCount)
                return false;
            v[j] = m.vertices + k[j] * 4;
        }
        return true;
    }
    // the one nearest in height to y, less than `least` from it; its height
    int Find(float x, float z, float y, float* height, float least = 3) const
    {
        const auto g = grid.find(rygar::road::Cloud::Key(int(std::floor(x / kCell)), int(std::floor(z / kCell))));
        int best = -1;
        if (g == grid.end())
            return -1;
        for (const int i : g->second)
        {
            const float* v[3];
            Corners(i, v);
            const double den = (double(v[1][2]) - v[2][2]) * (double(v[0][0]) - v[2][0]) + (double(v[2][0]) - v[1][0]) * (double(v[0][2]) - v[2][2]);
            if (std::abs(den) < 1e-8)
                continue;
            const double a = ((double(v[1][2]) - v[2][2]) * (x - v[2][0]) + (double(v[2][0]) - v[1][0]) * (z - v[2][2])) / den;
            const double b = ((double(v[2][2]) - v[0][2]) * (x - v[2][0]) + (double(v[0][0]) - v[2][0]) * (z - v[2][2])) / den;
            if (std::min({ a, b, 1 - a - b }) < -1e-3)
                continue;
            const float h = float(a * v[0][1] + b * v[1][1] + (1 - a - b) * v[2][1]), off = std::abs(h - y);
            if (off < least)
                least = off, best = i, *height = h;
        }
        return best;
    }
    int Surface(int i) const { return m.triangles[i * 12 + 6] & 31; }
};

// How far along the way from (x, z) to (x + dx, z + dz) the first wall near this triangle is, 0 .. 1; 1: none
inline float WallAcross(const rygar::RoadMesh& m, int triangle, float x, float z, float dx, float dz)
{
    float best = 1;
    if (!m.walls || !m.wallIndex)
        return best;
    uint32_t info;
    memcpy(&info, m.triangles + triangle * 12 + 8, 4);
    for (uint32_t i = info & 0xFFFFFF, end = i + (info >> 24); i < end; i++)
    {
        const uint8_t* w = m.walls + m.wallIndex[i] * 16;
        int16_t link;
        memcpy(&link, w + 12, 2);
        if (w[14] & 2)
            continue;
        float a[3], b[3];
        memcpy(a, w, 12), memcpy(b, w + 16 + (link < 0 ? link * 16 : 0), 12);
        const float ex = b[0] - a[0], ez = b[2] - a[2], cross = dx * ez - dz * ex;
        if (std::abs(cross) < 1e-6f)
            continue;
        const float t = ((a[0] - x) * ez - (a[2] - z) * ex) / cross, u = ((a[0] - x) * dz - (a[2] - z) * dx) / cross;
        if (t >= 0 && t < best && u >= 0 && u <= 1)
            best = t;
    }
    return best;
}

// legal: the track's limits, a byte a triangle: paved ground outside them (a cut, an escape road) is no road, unless the line itself is on it
inline void MeasureRoad(const rygar::RoadMesh& m, AiStation* at, int count, const uint8_t* legal = nullptr)
{
    const auto cut = [&](int i) { return legal && (m.triangles[i * 12 + 6] & 31) == 0 && !legal[i]; };
    constexpr float kStep = .25f, kFar = 15, kGap = .6f, kWall = .4f; // (narrower than that is a painted line's or a gutter's)
    const RoadUnder under(m);
    float above = 0; // the road over the line: the line's own height is rough, metres off in a dip or on a crest
    for (int n = 0; n < count; n++)
    {
        AiStation& s = at[n];
        // the game's course plane has y where the world has -z
        const float c = std::cos(s.heading), k = std::sin(s.heading);
        float here = s.z + above;
        int middle = under.Find(s.x, -s.y, here, &here);
        if (middle < 0)
            middle = under.Find(s.x, -s.y, s.z, &here, 8);
        if (middle >= 0)
            above = here - s.z;
        s.triangle = middle < 0 ? 0xFFFF : uint16_t(middle);
        s.surface = middle < 0 ? 0 : uint8_t(under.Surface(middle));
        const bool judged = middle >= 0 && !cut(middle);
        for (int side = -1; side <= 1; side += 2)
        {
            float height = here, reached = 0;
            for (float d = kStep; d <= kFar && d - reached <= kGap + kStep; d += kStep)
            {
                float h = height;
                const int i = under.Find(s.x + side * d * c, -(s.y + side * d * k), height, &h);
                if (i < 0 || !(rygar_weather_road(unsigned(under.Surface(i))) || under.Surface(i) == s.surface) || (judged && cut(i)))
                    continue;
                height = h, reached = d;
                if (const float wall = WallAcross(m, i, s.x, -s.y, side * d * c, -side * d * k); wall < 1)
                {
                    reached = std::max(wall * d - kWall, 0.0f);
                    break;
                }
            }
            (side < 0 ? s.minus : s.plus) = reached;
        }
    }
    // a single odd point (a joint of the mesh) is no narrow place, a narrow place is one for its neighbours too
    for (float AiStation::*side : { &AiStation::minus, &AiStation::plus })
    {
        std::vector<float> was(static_cast<size_t>(count));
        for (int i = 0; i < count; i++)
        {
            float a = at[(i + count - 1) % count].*side, b = at[i].*side, d = at[(i + 1) % count].*side;
            was[i] = std::max(std::min(a, b), std::min(std::max(a, b), d));
        }
        for (int i = 0; i < count; i++)
            at[i].*side = std::min({ was[(i + count - 1) % count], was[i], was[(i + 1) % count] });
    }
}
}
