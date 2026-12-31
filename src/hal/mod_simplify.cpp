// Fewer triangles for a mod car's model (mod_mesh.h). In a file of its own for its unit test: tests/mods.
#include "hal/mod_mesh.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <set>

namespace mods
{
// ---- fewer triangles: quadric edge collapse onto one of the edge's own ends, so every vertex left is one of the model's.
// A model's picture is in pieces that are elsewhere on the body than in the picture: a livery's bonnet beside its door. Where two
// meet, a place has a vertex of each, and a triangle that got one from the other piece would show all that lies between them in
// the picture. So a corner only moves to a vertex of its own piece, along an edge that piece has: the seams stay whole.
void Simplify(Mesh& mesh, size_t target)
{
    if (mesh.indices.size() / 3 <= target)
        return;
    // places: vertices at one position move together, whatever their normals and texture places
    std::map<std::array<float, 3>, uint32_t> places;
    std::vector<uint32_t> placeOf(mesh.vertices.size());
    std::vector<std::array<double, 3>> at;
    for (size_t i = 0; i < mesh.vertices.size(); i++)
    {
        const float* p = mesh.vertices[i].p;
        const auto [it, fresh] = places.emplace(std::array<float, 3>{ p[0], p[1], p[2] }, uint32_t(at.size()));
        if (fresh)
            at.push_back({ p[0], p[1], p[2] });
        placeOf[i] = it->second;
    }
    struct Quadric
    {
        double q[10] = {};
        void Plane(double a, double b, double c, double d, double w)
        {
            const double v[10] = { a * a, a * b, a * c, a * d, b * b, b * c, b * d, c * c, c * d, d * d };
            for (int i = 0; i < 10; i++) q[i] += v[i] * w;
        }
        double At(const std::array<double, 3>& p) const
        {
            return q[0] * p[0] * p[0] + 2 * q[1] * p[0] * p[1] + 2 * q[2] * p[0] * p[2] + 2 * q[3] * p[0] + q[4] * p[1] * p[1] + 2 * q[5] * p[1] * p[2] +
                2 * q[6] * p[1] + q[7] * p[2] * p[2] + 2 * q[8] * p[2] + q[9];
        }
    };
    using Tri = std::array<uint32_t, 3>; // vertices
    std::vector<Tri> tris;
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
        tris.push_back({ mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2] });
    std::vector<char> gone(tris.size());
    std::vector<std::vector<uint32_t>> around(at.size());
    std::vector<Quadric> quadric(at.size());
    struct Edge
    {
        int triangles = 0;
        uint32_t ends[2] = {}; // the vertices its first triangle has there
        bool seam = false;     // another has others
    };
    std::map<std::pair<uint32_t, uint32_t>, Edge> edges;
    size_t left = 0;
    const auto normal = [&](uint32_t a, uint32_t b, uint32_t c) {
        std::array<double, 3> e, g;
        for (int k = 0; k < 3; k++) e[k] = at[b][k] - at[a][k], g[k] = at[c][k] - at[a][k];
        return std::array<double, 3>{ e[1] * g[2] - e[2] * g[1], e[2] * g[0] - e[0] * g[2], e[0] * g[1] - e[1] * g[0] };
    };
    const auto sameUv = [&](uint32_t a, uint32_t b) {
        const float *x = mesh.vertices[a].uv, *y = mesh.vertices[b].uv;
        return std::fabs(x[0] - y[0]) < 1e-5f && std::fabs(x[1] - y[1]) < 1e-5f;
    };
    for (uint32_t t = 0; t < tris.size(); t++)
    {
        const uint32_t p[3] = { placeOf[tris[t][0]], placeOf[tris[t][1]], placeOf[tris[t][2]] };
        if (p[0] == p[1] || p[1] == p[2] || p[0] == p[2]) { gone[t] = 1; continue; }
        left++;
        auto n = normal(p[0], p[1], p[2]);
        const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        for (int k = 0; k < 3; k++)
        {
            around[p[k]].push_back(t);
            const std::pair<uint32_t, uint32_t> key = std::minmax(p[k], p[(k + 1) % 3]);
            uint32_t ends[2] = { tris[t][k], tris[t][(k + 1) % 3] };
            if (placeOf[ends[0]] != key.first) std::swap(ends[0], ends[1]);
            Edge& e = edges[key];
            if (!e.triangles++) e.ends[0] = ends[0], e.ends[1] = ends[1];
            else e.seam |= !sameUv(e.ends[0], ends[0]) || !sameUv(e.ends[1], ends[1]);
            if (l > 0)
                quadric[p[k]].Plane(n[0] / l, n[1] / l, n[2] / l, -(n[0] * at[p[0]][0] + n[1] * at[p[0]][1] + n[2] * at[p[0]][2]) / l, l);
        }
    }
    std::vector<char> border(at.size());
    for (const auto& [e, about] : edges)
        if (about.triangles == 1)
            border[e.first] = border[e.second] = 1;
    // an open edge keeps its line, and a seam too: a plane through it, upright on its triangle (else flat pieces, a mirror's glass say,
    // would cost nothing to take away)
    for (uint32_t t = 0; t < tris.size(); t++)
    {
        if (gone[t]) continue;
        const uint32_t p[3] = { placeOf[tris[t][0]], placeOf[tris[t][1]], placeOf[tris[t][2]] };
        const auto n = normal(p[0], p[1], p[2]);
        for (int k = 0; k < 3; k++)
        {
            const uint32_t a = p[k], b = p[(k + 1) % 3];
            if (const Edge& about = edges.find(std::minmax(a, b))->second; about.triangles != 1 && !about.seam) continue;
            const std::array<double, 3> e{ at[b][0] - at[a][0], at[b][1] - at[a][1], at[b][2] - at[a][2] };
            const std::array<double, 3> u{ e[1] * n[2] - e[2] * n[1], e[2] * n[0] - e[0] * n[2], e[0] * n[1] - e[1] * n[0] };
            const double l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
            if (l <= 0) continue;
            for (uint32_t x : { a, b })
                quadric[x].Plane(u[0] / l, u[1] / l, u[2] / l, -(u[0] * at[a][0] + u[1] * at[a][1] + u[2] * at[a][2]) / l, e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
        }
    }
    struct Step
    {
        double cost;
        uint32_t from, to, stampFrom, stampTo;
        bool operator<(const Step& o) const { return cost > o.cost; }
    };
    std::vector<uint32_t> stamp(at.size());
    std::priority_queue<Step> steps;
    const auto offer = [&](uint32_t a, uint32_t b) {
        for (int turn = 0; turn < 2; turn++, std::swap(a, b))
        {
            if (border[a] && !border[b]) continue; // a border only moves along itself
            Quadric q = quadric[a];
            for (int i = 0; i < 10; i++) q.q[i] += quadric[b].q[i];
            double d = 0;
            for (int k = 0; k < 3; k++) d += (at[a][k] - at[b][k]) * (at[a][k] - at[b][k]);
            steps.push({ std::max(0.0, q.At(at[b])) * (border[a] ? 20 : 1) + d * (border[a] ? 1e-4 : 1e-7), a, b, stamp[a], stamp[b] });
        }
    };
    for (const auto& e : edges)
        offer(e.first.first, e.first.second);
    const auto uvArea = [&](const Tri& t) {
        const float *a = mesh.vertices[t[0]].uv, *b = mesh.vertices[t[1]].uv, *c = mesh.vertices[t[2]].uv;
        return double(b[0] - a[0]) * (c[1] - a[1]) - double(b[1] - a[1]) * (c[0] - a[0]);
    };
    bool whole = true; // the seams are; not for a model that can't be made small enough so
    std::vector<std::pair<uint32_t, uint32_t>> along, picks; // the merged edge's two vertices in each piece; what becomes what
    while (left > target)
    {
        if (steps.empty())
        {
            if (!whole) break;
            whole = false;
            std::set<std::pair<uint32_t, uint32_t>> still;
            for (uint32_t t = 0; t < tris.size(); t++)
                for (int k = 0; k < 3 && !gone[t]; k++) still.insert(std::minmax(placeOf[tris[t][k]], placeOf[tris[t][(k + 1) % 3]]));
            for (const auto& [a, b] : still) offer(a, b);
            continue;
        }
        const Step s = steps.top();
        steps.pop();
        if (s.stampFrom != stamp[s.from] || s.stampTo != stamp[s.to])
            continue;
        // no triangle may turn over
        bool turns = false;
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            uint32_t p[3] = { placeOf[tris[t][0]], placeOf[tris[t][1]], placeOf[tris[t][2]] };
            if (p[0] == s.to || p[1] == s.to || p[2] == s.to) continue;
            const auto a = normal(p[0], p[1], p[2]);
            for (uint32_t& x : p) if (x == s.from) x = s.to;
            const auto b = normal(p[0], p[1], p[2]);
            const double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
            const double la = a[0] * a[0] + a[1] * a[1] + a[2] * a[2], lb = b[0] * b[0] + b[1] * b[1] + b[2] * b[2];
            if (dot <= 0.2 * std::sqrt(la * lb)) { turns = true; break; }
        }
        if (turns)
            continue;
        // each corner takes the vertex at the new place that is most like its own, of those of its piece of the picture
        along.clear(), picks.clear();
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            uint32_t a = ~0u, b = ~0u;
            for (uint32_t v : tris[t])
                if (placeOf[v] == s.from) a = v;
                else if (placeOf[v] == s.to) b = v;
            if (b != ~0u) along.emplace_back(a, b);
        }
        std::vector<uint32_t> there;
        for (uint32_t t : around[s.to])
            if (!gone[t])
                for (uint32_t v : tris[t])
                    if (placeOf[v] == s.to) there.push_back(v);
        std::sort(there.begin(), there.end());
        there.erase(std::unique(there.begin(), there.end()), there.end());
        const auto pickFor = [&](uint32_t v) {
            for (const auto& [was, pick] : picks)
                if (was == v) return pick;
            const Vertex& was = mesh.vertices[v];
            double best = 1e30;
            uint32_t pick = ~0u;
            for (uint32_t c : there)
            {
                if (whole && std::none_of(along.begin(), along.end(), [&](const auto& e) { return sameUv(e.first, v) && sameUv(e.second, c); })) continue;
                const Vertex& x = mesh.vertices[c];
                const double du = x.uv[0] - was.uv[0], dv = x.uv[1] - was.uv[1];
                const double score = 4 * (du * du + dv * dv) + 1 - (x.n[0] * was.n[0] + x.n[1] * was.n[1] + x.n[2] * was.n[2]);
                if (score < best) best = score, pick = c;
            }
            picks.emplace_back(v, pick);
            return pick;
        };
        bool torn = false;
        for (uint32_t t : around[s.from])
        {
            if (!whole || torn) break;
            if (gone[t]) continue;
            Tri now = tris[t];
            bool flat = false;
            for (uint32_t v : now) flat |= placeOf[v] == s.to;
            if (flat) continue;
            for (uint32_t& v : now)
                if (placeOf[v] == s.from && (v = pickFor(v)) == ~0u) torn = true;
            // nor turn over in the picture
            if (!torn) torn = uvArea(tris[t]) * uvArea(now) < 0;
        }
        if (torn)
            continue;
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            bool flat = false;
            for (uint32_t v : tris[t]) flat |= placeOf[v] == s.to;
            if (flat) { gone[t] = 1, left--; continue; }
            for (uint32_t& v : tris[t])
                if (placeOf[v] == s.from)
                    if (const uint32_t pick = pickFor(v); pick != ~0u) v = pick;
            around[s.to].push_back(t);
        }
        around[s.from].clear();
        for (int i = 0; i < 10; i++) quadric[s.to].q[i] += quadric[s.from].q[i];
        stamp[s.from]++, stamp[s.to]++;
        auto& list = around[s.to];
        std::erase_if(list, [&](uint32_t t) { return gone[t] != 0; });
        std::vector<uint32_t> nearest;
        for (uint32_t t : list)
            for (uint32_t v : tris[t])
                if (placeOf[v] != s.to) nearest.push_back(placeOf[v]);
        std::sort(nearest.begin(), nearest.end());
        nearest.erase(std::unique(nearest.begin(), nearest.end()), nearest.end());
        for (uint32_t n : nearest)
            offer(n, s.to);
    }
    mesh.indices.clear();
    for (size_t t = 0; t < tris.size(); t++)
        if (!gone[t])
            mesh.indices.insert(mesh.indices.end(), tris[t].begin(), tris[t].end());
}
}
