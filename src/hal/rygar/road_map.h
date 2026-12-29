#pragma once
// Which triangles of a course's collision mesh (its RNW4 block) may be driven on, worked out from the mesh itself: the paved
// surface (type 0) in one piece with the middle of the track, the pit lane beside the pit boxes, and small loose pieces along
// the road. What is left of the paved surface is a cut. Only courses where that is clear get a map.
// Adapted from generate-road-maps.py of the PS2 mod "Gran Turismo 4 Rygar Edition", by its author's permission.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "hal/memory.h"

namespace hal::rygar
{
struct RoadMesh
{
    const uint8_t* checkpoints; // 40 bytes each: the middle at +0xC (x, y, z), the way along at +0x24
    int checkpointCount;
    const float* vertices; // 4 floats each
    int vertexCount;
    const uint8_t* triangles; // 12 bytes each: three u16 vertices, the surface at +6
    int triangleCount;
    const float* boxes; // the pit boxes: 6 of x, y, z, heading
    const uint8_t* walls; // 16 bytes each: a point (x, y, z), where its line goes on (s16: below 0, that far from the next one), what it is (1: a corner, 2: not solid)
    const int16_t* wallIndex; // the walls near a triangle: from the low 24 bits of its word at +8, as many as the high 8 say (func_003E6A58)
};
struct RoadMap
{
    std::vector<uint8_t> legal; // a byte a triangle
    std::string why;            // no map: why not
    bool drawn = false;         // the author's own limits (road_data.h)
};

// The mesh of a course the game has loaded
inline bool MeshOf(const void* runway, RoadMesh& m)
{
    if (!runway || memcmp(runway, "RNW4", 4))
        return false;
    const uint8_t* r = static_cast<const uint8_t*>(runway);
    const auto count = [&](int at) { uint16_t v; memcpy(&v, r + at, 2); return int(v); };
    const auto pointer = [&](int at) { uint32_t v; memcpy(&v, r + at, 4); return v ? static_cast<const uint8_t*>(hal::Ptr(v)) : nullptr; };
    m.checkpoints = pointer(0x60), m.checkpointCount = count(0x3C);
    m.vertices = reinterpret_cast<const float*>(pointer(0x74)), m.vertexCount = count(0x46);
    m.triangles = pointer(0x78), m.triangleCount = count(0x48);
    m.walls = pointer(0x84), m.wallIndex = reinterpret_cast<const int16_t*>(pointer(0x8C));
    m.boxes = reinterpret_cast<const float*>(m.checkpoints - 96);
    return m.triangles && m.triangleCount && m.vertices;
}

const RoadMap& LimitsOf(const RoadMesh& m, uint32_t hash); // the track's limits on it (rygar.cpp); hash: RoadMeshHash of its triangles

// FNV-1a over the triangles, a 32-bit word at a time: which mesh it is
inline uint32_t RoadMeshHash(const uint8_t* triangles, int count)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < count * 3; i++)
    {
        uint32_t w;
        memcpy(&w, triangles + i * 4, 4);
        h = (h ^ w) * 16777619u;
    }
    return h;
}

namespace road
{
struct Point
{
    double x, z;
};
struct Box
{
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30;
    void Add(const Point& p) { x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), z0 = std::min(z0, p.z), z1 = std::max(z1, p.z); }
    double Gap(const Box& b) const { return std::hypot(std::max({ x0 - b.x1, b.x0 - x1, 0.0 }), std::max({ z0 - b.z1, b.z0 - z1, 0.0 })); }
};
// points for "is one of these within d of p", in squares of a grid
struct Cloud
{
    static constexpr double kCell = 30;
    std::unordered_map<int64_t, std::vector<Point>> cells;
    Box box;
    static int64_t Key(int x, int z) { return int64_t(x) << 32 ^ uint32_t(z); }
    void Add(const Point& p) { cells[Key(int(std::floor(p.x / kCell)), int(std::floor(p.z / kCell)))].push_back(p), box.Add(p); }
    bool Near(const Point& p, double d) const
    {
        for (int x = int(std::floor((p.x - d) / kCell)); x <= int(std::floor((p.x + d) / kCell)); x++)
            for (int z = int(std::floor((p.z - d) / kCell)); z <= int(std::floor((p.z + d) / kCell)); z++)
                if (const auto c = cells.find(Key(x, z)); c != cells.end())
                    for (const Point& q : c->second)
                        if ((q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z) <= d * d)
                            return true;
        return false;
    }
    bool Near(const std::vector<Point>& ps, const Box& b, double d) const
    {
        if (cells.empty() || box.Gap(b) > d)
            return false;
        for (const Point& p : ps)
            if (Near(p, d))
                return true;
        return false;
    }
};
}

inline RoadMap MakeRoadMap(const RoadMesh& m)
{
    using namespace road;
    RoadMap out;
    const auto vertex = [&](int i) { return Point{ m.vertices[i * 4], m.vertices[i * 4 + 2] }; };
    // the pit boxes: the table can be missing (then this is something else)
    if (m.boxes)
    {
        double lo[3] = { 1e30, 1e30, 1e30 }, hi[3] = { -1e30, -1e30, -1e30 }, least = 1e30, most = 0;
        for (int i = 0; i < m.vertexCount; i++)
            for (int k = 0; k < 3; k++)
                lo[k] = std::min(lo[k], double(m.vertices[i * 4 + k])), hi[k] = std::max(hi[k], double(m.vertices[i * 4 + k]));
        bool good = true;
        for (int i = 0; i < 6; i++)
            for (int k = 0; k < 4; k++)
                good = good && std::isfinite(m.boxes[i * 4 + k]) && (k == 3 || (m.boxes[i * 4 + k] >= lo[k] - 60 && m.boxes[i * 4 + k] <= hi[k] + 60));
        for (int i = 1; good && i < 6; i++)
        {
            const double d = std::hypot(double(m.boxes[i * 4]) - m.boxes[i * 4 - 4], double(m.boxes[i * 4 + 2]) - m.boxes[i * 4 - 2]);
            least = std::min(least, d), most = std::max(most, d);
        }
        if (!good || least < 3.0 || most / least > 2.2)
            return out.why = "no pit box table", out;
    }
    else
        return out.why = "no pit box table", out;

    // the paved pieces: triangles that share an edge
    const int n = m.triangleCount;
    std::vector<int> parent(n), tri(size_t(n) * 3);
    const auto root = [&](int i) {
        while (parent[i] != i)
            i = parent[i] = parent[parent[i]];
        return i;
    };
    const auto paved = [&](int i) { return m.triangles[i * 12 + 6] == 0; };
    std::unordered_map<uint32_t, int> first;
    first.reserve(size_t(n) * 2);
    for (int i = 0; i < n; i++)
    {
        parent[i] = i;
        uint16_t v[3];
        memcpy(v, m.triangles + i * 12, 6);
        for (int k = 0; k < 3; k++)
        {
            if (v[k] >= m.vertexCount)
                return out.why = "a damaged mesh", out;
            tri[i * 3 + k] = v[k];
        }
        if (!paved(i))
            continue;
        for (int k = 0; k < 3; k++)
        {
            const uint32_t a = v[k], b = v[(k + 1) % 3];
            const auto [at, fresh] = first.try_emplace(std::min(a, b) << 16 | std::max(a, b), i);
            if (fresh)
                continue;
            const int x = root(i), y = root(at->second);
            parent[std::max(x, y)] = std::min(x, y);
        }
    }
    // the pieces under each checkpoint's middle. Its height is no use (0 on some courses), so an overpass counts as well: that
    // can hide a cut, but never punishes a car on the racing line
    constexpr double kCell = 24;
    std::unordered_map<int64_t, std::vector<int>> grid;
    for (int i = 0; i < n; i++)
        if (paved(i))
        {
            Box b;
            for (int k = 0; k < 3; k++)
                b.Add(vertex(tri[i * 3 + k]));
            for (int x = int(std::floor(b.x0 / kCell)); x <= int(std::floor(b.x1 / kCell)); x++)
                for (int z = int(std::floor(b.z0 / kCell)); z <= int(std::floor(b.z1 / kCell)); z++)
                    grid[Cloud::Key(x, z)].push_back(i);
        }
    std::map<int, bool> isRoad;
    int covered = 0;
    for (int c = 0; c < m.checkpointCount; c++)
    {
        float mid[3];
        memcpy(mid, m.checkpoints + c * 40 + 12, 12);
        const double x = mid[0], z = mid[2];
        std::vector<int> found;
        if (const auto g = grid.find(Cloud::Key(int(std::floor(x / kCell)), int(std::floor(z / kCell)))); g != grid.end())
            for (const int i : g->second)
            {
                const Point a = vertex(tri[i * 3]), b = vertex(tri[i * 3 + 1]), d = vertex(tri[i * 3 + 2]);
                const double den = (b.z - d.z) * (a.x - d.x) + (d.x - b.x) * (a.z - d.z);
                if (std::abs(den) <= 1e-8)
                    continue;
                const double u = ((b.z - d.z) * (x - d.x) + (d.x - b.x) * (z - d.z)) / den, v = ((d.z - a.z) * (x - d.x) + (a.x - d.x) * (z - d.z)) / den;
                if (std::min({ u, v, 1 - u - v }) >= -1e-4)
                    if (const int r = root(i); std::find(found.begin(), found.end(), r) == found.end())
                        found.push_back(r);
            }
        covered += found.size() == 1;
        for (const int r : found)
            isRoad[r] = true;
    }
    if (isRoad.empty())
        return out.why = "no checkpoint on the paved surface", out;
    if (covered < 0.85 * m.checkpointCount)
        return out.why = "only " + std::to_string(covered) + " of " + std::to_string(m.checkpointCount) + " checkpoints on one paved piece", out;

    struct Piece
    {
        std::vector<int> tris;
        std::vector<Point> points;
        Box box;
        bool pit = false;
    };
    std::map<int, Piece> pieces;
    Cloud roadPoints, boxPoints;
    out.legal.assign(size_t(n), 0);
    for (int i = 0; i < n; i++)
        if (paved(i))
        {
            const int r = root(i);
            const bool road = isRoad.count(r);
            Piece* p = road ? nullptr : &pieces[r];
            out.legal[i] = road;
            if (p)
                p->tris.push_back(i);
            for (int k = 0; k < 3; k++)
            {
                const Point v = vertex(tri[i * 3 + k]);
                if (road)
                    roadPoints.Add(v);
                else
                    p->points.push_back(v), p->box.Add(v);
            }
        }
    for (int i = 0; i < 6; i++)
        boxPoints.Add({ m.boxes[i * 4], m.boxes[i * 4 + 2] });
    // the pit lane: near the boxes, and whatever carries on from it (painted lines cut a long one into pieces)
    Cloud pit;
    const auto take = [&](Piece& p) {
        p.pit = true;
        for (const Point& v : p.points)
            pit.Add(v);
    };
    for (auto& [r, p] : pieces)
        if (boxPoints.Near(p.points, p.box, 60.0))
            take(p);
    for (bool grown = true; grown;)
    {
        grown = false;
        for (auto& [r, p] : pieces)
            if (!p.pit && pit.Near(p.points, p.box, 1.5))
                take(p), grown = true;
    }
    for (auto& [r, p] : pieces)
        if (p.pit || (p.tris.size() <= 12 && roadPoints.Near(p.points, p.box, 30.0)))
            for (const int i : p.tris)
                out.legal[i] = 1;
    return out;
}
}
