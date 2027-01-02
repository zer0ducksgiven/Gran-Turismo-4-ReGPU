// Fewer triangles for a mod car's model (mod_mesh.h). In a file of its own for its unit test: tests/mods.
#include "hal/mod_mesh.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <tuple>

namespace mods
{
namespace
{
using V3 = std::array<double, 3>;
V3 Minus(const V3& a, const V3& b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
V3 Cross(const V3& a, const V3& b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
double Dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// Places: the vertices of all the meshes at one position move together, whatever their normals, pictures and materials: where two
// materials meet stays shut. (0.05 mm: exporters round. A hinged part is on its own, it moves away from the rest.)
struct Places
{
    std::vector<V3> at;
    std::vector<uint32_t> of; // by vertex, of the meshes one after the other
    explicit Places(const std::vector<Mesh>& meshes)
    {
        std::map<std::array<int64_t, 4>, uint32_t> seen;
        for (const Mesh& m : meshes)
            for (const Vertex& v : m.vertices)
            {
                const auto grid = [](float f) { return int64_t(std::llround(double(f) * 20000)); };
                const auto [it, fresh] = seen.emplace(std::array<int64_t, 4>{ grid(v.p[0]), grid(v.p[1]), grid(v.p[2]), m.mover }, uint32_t(at.size()));
                if (fresh) at.push_back({ v.p[0], v.p[1], v.p[2] });
                of.push_back(it->second);
            }
    }
};
}

// ---- what can be seen of a car: its triangles drawn from all around it and from its seats, as far off as they lie
void Seen(std::vector<Mesh>& meshes, const std::vector<char>& clear)
{
    struct Tri
    {
        uint32_t p[3];
        bool clear;
        uint8_t seen = 0; // 1: from the seats alone, 2: through glass, 3: from outside
    };
    const Places places(meshes);
    std::vector<Tri> tris;
    uint32_t first = 0;
    for (const Mesh& m : meshes)
    {
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3)
            tris.push_back({ { places.of[first + m.indices[i]], places.of[first + m.indices[i + 1]], places.of[first + m.indices[i + 2]] }, clear[size_t(m.material)] != 0 || m.mover >= 0 }); // (what moves out of the way hides nothing)
        first += uint32_t(m.vertices.size());
    }
    if (tris.empty()) return;
    V3 low = places.at[0], high = low;
    for (const V3& p : places.at)
        for (size_t k = 0; k < 3; k++) low[k] = std::min(low[k], p[k]), high[k] = std::max(high[k], p[k]);
    const V3 middle{ (low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2 };
    const double reach = std::max(1e-6, std::sqrt(Dot(Minus(high, low), Minus(high, low))) / 2);

    constexpr int kSide = 640;
    struct Pixel
    {
        float solid, glass;
        uint32_t tri;
    };
    std::vector<Pixel> picture(size_t(kSide) * kSide);
    std::vector<V3> on(places.at.size()); // in the picture: x, y, how far
    const auto draw = [&](bool inside) {
        std::fill(picture.begin(), picture.end(), Pixel{ 1e30f, 1e30f, ~0u });
        for (uint32_t t = 0; t < tris.size(); t++)
        {
            const V3 &a = on[tris[t].p[0]], &b = on[tris[t].p[1]], &c = on[tris[t].p[2]];
            if (a[2] <= 0 || b[2] <= 0 || c[2] <= 0) continue; // (beside the eye: what it would hide counts as seen)
            const double area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            if (area == 0) continue;
            const int x0 = int(std::max(0.0, std::ceil(std::min({ a[0], b[0], c[0] }) - 0.5))), x1 = int(std::min(kSide - 1.0, std::floor(std::max({ a[0], b[0], c[0] }) - 0.5)));
            const int y0 = int(std::max(0.0, std::ceil(std::min({ a[1], b[1], c[1] }) - 0.5))), y1 = int(std::min(kSide - 1.0, std::floor(std::max({ a[1], b[1], c[1] }) - 0.5)));
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++)
                {
                    const double px = x + 0.5, py = y + 0.5;
                    const double u = ((b[0] - px) * (c[1] - py) - (b[1] - py) * (c[0] - px)) / area, v = ((c[0] - px) * (a[1] - py) - (c[1] - py) * (a[0] - px)) / area, w = 1 - u - v;
                    if (u < 0 || v < 0 || w < 0) continue;
                    const float far = float(u * a[2] + v * b[2] + w * c[2]);
                    Pixel& q = picture[size_t(y) * kSide + size_t(x)];
                    if (tris[t].clear) { q.glass = std::min(q.glass, far); tris[t].seen = std::max<uint8_t>(tris[t].seen, inside ? 1 : 3); }
                    else if (far < q.solid) q.solid = far, q.tri = t;
                }
        }
        for (const Pixel& q : picture)
            if (q.tri != ~0u) tris[q.tri].seen = std::max<uint8_t>(tris[q.tri].seen, inside ? 1 : q.glass < q.solid - 0.002f ? 2 : 3);
    };
    // from outside: as from far off, at four heights, the lowest from under the sills
    for (const double up : { -0.35, 0.05, 0.4, 0.9 })
        for (int i = 0; i < 12; i++)
        {
            const double turn = (i + up) * 6.283185307179586 / 12, flat = std::cos(up);
            const V3 z{ flat * std::sin(turn), -std::sin(up), flat * std::cos(turn) }, x{ std::cos(turn), 0, -std::sin(turn) }, y = Cross(z, x);
            for (size_t i2 = 0; i2 < on.size(); i2++)
            {
                const V3 d = Minus(places.at[i2], middle);
                on[i2] = { (Dot(d, x) / reach + 1) * kSide / 2, (Dot(d, y) / reach + 1) * kSide / 2, Dot(d, z) + 2 * reach };
            }
            draw(false);
        }
    // from the seats: six ways from where a head is
    for (const double side : { -0.2, 0.2 })
    {
        const V3 eye{ middle[0] + side * (high[0] - low[0]), low[1] + 0.78 * (high[1] - low[1]), middle[2] };
        for (int way = 0; way < 6; way++)
        {
            const size_t z = size_t(way / 2), x = (z + 1) % 3, y = (z + 2) % 3;
            for (size_t i = 0; i < on.size(); i++)
            {
                const V3 d = Minus(places.at[i], eye);
                const double far = way & 1 ? -d[z] : d[z];
                on[i] = far > 0.02 ? V3{ (d[x] / far + 1) * kSide / 2, (d[y] / far + 1) * kSide / 2, far } : V3{ 0, 0, -1 };
            }
            draw(true);
        }
    }
    // small ones fall between the pictures' pixels: what touches one that is seen is seen
    std::vector<uint8_t> seen(places.at.size());
    for (const Tri& t : tris)
        for (const uint32_t p : t.p) seen[p] = std::max(seen[p], t.seen);
    size_t t = 0;
    for (Mesh& m : meshes)
    {
        m.weight.clear();
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3, t++)
        {
            const uint8_t best = std::max({ seen[tris[t].p[0]], seen[tris[t].p[1]], seen[tris[t].p[2]] });
            m.weight.push_back(best == 3 ? 1.0f : best == 2 ? 0.2f : best == 1 ? kFromSeats : 0.0f);
        }
    }
}

// ---- fewer triangles: quadric edge collapse onto one of the edge's own ends, so every vertex left is one of the model's.
// All the meshes at once: the least visible step of the whole car is the next, and neighbours of two materials go along together.
// A model's picture is in pieces that are elsewhere on the body than in the picture: a livery's bonnet beside its door. Where two
// meet, a place has a vertex of each, and a triangle that got one from the other piece would show all that lies between them in
// the picture. So a corner only takes a vertex of its own piece and mesh, along an edge that piece has, or a new one that goes on
// with its own piece: the seams stay whole.
void Simplify(std::vector<Mesh>& meshes, size_t target)
{
    size_t have = 0;
    for (const Mesh& m : meshes) have += m.indices.size() / 3;
    if (have <= target)
        return;
    const Places places(meshes);
    const std::vector<V3>& at = places.at;
    std::vector<uint32_t> placeOf = places.of;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> meshOf, firstOf;
    struct Quadric
    {
        double q[10] = {};
        void Plane(const V3& n, double d, double w)
        {
            const double v[10] = { n[0] * n[0], n[0] * n[1], n[0] * n[2], n[0] * d, n[1] * n[1], n[1] * n[2], n[1] * d, n[2] * n[2], n[2] * d, d * d };
            for (int i = 0; i < 10; i++) q[i] += v[i] * w;
        }
        double At(const V3& p) const
        {
            return q[0] * p[0] * p[0] + 2 * q[1] * p[0] * p[1] + 2 * q[2] * p[0] * p[2] + 2 * q[3] * p[0] + q[4] * p[1] * p[1] + 2 * q[5] * p[1] * p[2] +
                2 * q[6] * p[1] + q[7] * p[2] * p[2] + 2 * q[8] * p[2] + q[9];
        }
    };
    struct Tri
    {
        uint32_t v[3];
        float weight;
    };
    std::vector<Tri> tris;
    for (size_t k = 0; k < meshes.size(); k++)
    {
        const Mesh& m = meshes[k];
        const uint32_t first = uint32_t(vertices.size());
        firstOf.push_back(first);
        for (const Vertex& v : m.vertices) vertices.push_back(v), meshOf.push_back(uint32_t(k));
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3)
            tris.push_back({ { first + m.indices[i], first + m.indices[i + 1], first + m.indices[i + 2] }, i / 3 < m.weight.size() ? m.weight[i / 3] : 1.0f });
    }
    std::vector<char> gone(tris.size());
    std::vector<std::vector<uint32_t>> around(at.size());
    std::vector<Quadric> quadric(at.size());
    const auto normal = [&](uint32_t a, uint32_t b, uint32_t c) { return Cross(Minus(at[b], at[a]), Minus(at[c], at[a])); };
    const auto sameCorner = [&](uint32_t a, uint32_t b) {
        // At a shared position even identical UVs can belong to opposite sides of a shading seam.
        const Vertex &va = vertices[a], &vb = vertices[b];
        for (int k = 0; k < 3; ++k)
            if (std::fabs(va.n[k] - vb.n[k]) > 1e-5f) return false;
        const float *x = va.uv, *y = vb.uv;
        return meshOf[a] == meshOf[b] && std::fabs(x[0] - y[0]) < 1e-5f && std::fabs(x[1] - y[1]) < 1e-5f;
    };
    struct Side // of a triangle: an edge's places, lower first, and the vertices there
    {
        uint32_t a, b, va, vb, tri;
    };
    std::vector<Side> sides;
    size_t left = 0;
    for (uint32_t t = 0; t < tris.size(); t++)
    {
        const uint32_t* v = tris[t].v;
        const uint32_t p[3] = { placeOf[v[0]], placeOf[v[1]], placeOf[v[2]] };
        if (p[0] == p[1] || p[1] == p[2] || p[0] == p[2] || tris[t].weight <= 0) { gone[t] = 1; continue; } // (nobody sees it)
        left++;
        const V3 n = normal(p[0], p[1], p[2]);
        const double l = std::sqrt(Dot(n, n));
        for (int k = 0; k < 3; k++)
        {
            around[p[k]].push_back(t);
            Side s{ p[k], p[(k + 1) % 3], v[k], v[(k + 1) % 3], t };
            if (s.a > s.b) std::swap(s.a, s.b), std::swap(s.va, s.vb);
            sides.push_back(s);
            if (l > 0) quadric[p[k]].Plane({ n[0] / l, n[1] / l, n[2] / l }, -Dot(n, at[p[0]]) / l, l * tris[t].weight);
        }
    }
    std::sort(sides.begin(), sides.end(), [](const Side& x, const Side& y) { return std::tie(x.a, x.b, x.tri) < std::tie(y.a, y.b, y.tri); });
    std::vector<char> border(at.size());
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    for (size_t i = 0, end; i < sides.size(); i = end)
    {
        bool seam = false;
        for (end = i; end < sides.size() && sides[end].a == sides[i].a && sides[end].b == sides[i].b; end++)
            seam |= !sameCorner(sides[i].va, sides[end].va) || !sameCorner(sides[i].vb, sides[end].vb);
        const uint32_t a = sides[i].a, b = sides[i].b;
        edges.emplace_back(a, b);
        if (end == i + 1) border[a] = border[b] = 1;
        else if (!seam) continue;
        // an open edge keeps its line, and a seam too: a plane through it, upright on its triangle (else flat pieces, a mirror's glass
        // say, would cost nothing to take away)
        for (size_t k = i; k < end; k++)
        {
            const uint32_t* v = tris[sides[k].tri].v;
            const V3 e = Minus(at[b], at[a]), u = Cross(e, normal(placeOf[v[0]], placeOf[v[1]], placeOf[v[2]]));
            const double l = std::sqrt(Dot(u, u));
            if (l <= 0) continue;
            for (uint32_t x : { a, b }) quadric[x].Plane({ u[0] / l, u[1] / l, u[2] / l }, -Dot(u, at[a]) / l, Dot(e, e) * tris[sides[k].tri].weight);
        }
    }
    sides = {};
    // the pieces that touch nothing else: a bolt or a badge can't get smaller than a few triangles, so one can also go as a whole, as if
    // all of it had moved by its size
    struct Piece
    {
        std::vector<uint32_t> tris;
        size_t left = 0;
        double area = 0, cost = 0;
    };
    double total = 0;
    std::vector<uint32_t> root(at.size()), pieceOf(at.size(), ~0u);
    for (uint32_t i = 0; i < root.size(); i++) root[i] = i;
    const auto top = [&](uint32_t i) {
        while (root[i] != i) i = root[i] = root[root[i]];
        return i;
    };
    for (const auto& [a, b] : edges) root[top(a)] = top(b);
    std::vector<Piece> pieces;
    for (uint32_t t = 0; t < tris.size(); t++)
        if (!gone[t])
        {
            uint32_t& piece = pieceOf[top(placeOf[tris[t].v[0]])];
            if (piece == ~0u) piece = uint32_t(pieces.size()), pieces.emplace_back();
            pieces[piece].tris.push_back(t);
        }
    for (Piece& piece : pieces)
    {
        V3 low{ 1e30, 1e30, 1e30 }, high{ -1e30, -1e30, -1e30 };
        for (uint32_t t : piece.tris)
        {
            const uint32_t p[3] = { placeOf[tris[t].v[0]], placeOf[tris[t].v[1]], placeOf[tris[t].v[2]] };
            const V3 n = normal(p[0], p[1], p[2]);
            piece.area += std::sqrt(Dot(n, n)) * tris[t].weight;
            for (uint32_t x : p)
                for (size_t k = 0; k < 3; k++) low[k] = std::min(low[k], at[x][k]), high[k] = std::max(high[k], at[x][k]);
        }
        piece.left = piece.tris.size();
        total += piece.area;
        piece.cost = piece.area * Dot(Minus(high, low), Minus(high, low));
    }
    constexpr uint32_t kPiece = ~0u; // as a step's end: all of piece `from` goes
    struct Step
    {
        double cost;
        uint32_t from, to, stampFrom, stampTo;
        bool known; // the cost is with what it does to the shading and the picture
        bool operator<(const Step& o) const { return std::tie(cost, from, to) > std::tie(o.cost, o.from, o.to); }
    };
    std::vector<uint32_t> stamp(at.size());
    std::priority_queue<Step> steps;
    const auto offer = [&](uint32_t a, uint32_t b) {
        for (int turn = 0; turn < 2; turn++, std::swap(a, b))
        {
            if (border[a] && !border[b]) continue; // a border only moves along itself
            Quadric q = quadric[a];
            for (int i = 0; i < 10; i++) q.q[i] += quadric[b].q[i];
            const V3 d = Minus(at[a], at[b]);
            steps.push({ std::max(0.0, q.At(at[b])) * (border[a] ? 20 : 1) + Dot(d, d) * (border[a] ? 1e-4 : 1e-7), a, b, stamp[a], stamp[b], false });
        }
    };
    for (const auto& [a, b] : edges) offer(a, b);
    // (a step takes two triangles away, this one all that are left of the piece)
    const auto offerPiece = [&](uint32_t i) { steps.push({ pieces[i].cost * 2 / double(std::max<size_t>(pieces[i].left, 2)), i, kPiece, uint32_t(pieces[i].left), 0, true }); };
    for (uint32_t i = 0; i < pieces.size(); i++)
        if (pieces[i].area < total / 20) offerPiece(i); // (never one that is much of the car)
    const auto uvArea = [](const Vertex& a, const Vertex& b, const Vertex& c) {
        return double(b.uv[0] - a.uv[0]) * (c.uv[1] - a.uv[1]) - double(b.uv[1] - a.uv[1]) * (c.uv[0] - a.uv[0]);
    };
    struct Pick // what a corner becomes
    {
        uint32_t was, is; // vertices; ~0: `made`
        Vertex made;
    };
    bool strict = true; // no triangle may turn over; not for a model that can't be made small enough so
    std::vector<std::pair<uint32_t, uint32_t>> along; // the merged edge's two vertices, in each piece that has it
    std::vector<Pick> picks;
    std::vector<uint32_t> there, nearest;
    std::vector<Step> refused;
    size_t again = 0, since = ~size_t(0);
    while (left > target)
    {
        // what was refused may do by now, with other corners around it
        if (left < again || steps.empty())
        {
            const bool moved = left < since;
            again = left - left / 16, since = left;
            if (moved)
            {
                for (const Step& r : refused)
                    if (r.stampFrom == stamp[r.from] && r.stampTo == stamp[r.to]) steps.push(r);
                refused.clear();
            }
        }
        if (steps.empty())
        {
            if (!strict) break;
            strict = false;
            edges.clear();
            for (uint32_t t = 0; t < tris.size(); t++)
                for (int k = 0; k < 3 && !gone[t]; k++) edges.push_back(std::minmax(placeOf[tris[t].v[k]], placeOf[tris[t].v[(k + 1) % 3]]));
            std::sort(edges.begin(), edges.end());
            edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
            for (const auto& [a, b] : edges) offer(a, b);
            if (steps.empty()) break;
        }
        Step s = steps.top();
        steps.pop();
        if (s.to == kPiece)
        {
            Piece& piece = pieces[s.from];
            if (s.stampFrom != piece.left) { if (piece.left) offerPiece(s.from); continue; }
            for (uint32_t t : piece.tris)
                if (!gone[t]) gone[t] = 1, left--;
            piece.left = 0;
            continue;
        }
        if (s.stampFrom != stamp[s.from] || s.stampTo != stamp[s.to])
            continue;
        // each corner takes the vertex at the new place that is of its piece of the picture (the most like its own, of several); if there is
        // none, one is made, with what its piece of the picture would have there if it went on
        along.clear(), picks.clear(), there.clear();
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            uint32_t a = ~0u, b = ~0u;
            for (uint32_t v : tris[t].v)
                if (placeOf[v] == s.from) a = v;
                else if (placeOf[v] == s.to) b = v;
            if (b != ~0u) along.emplace_back(a, b);
        }
        for (uint32_t t : around[s.to])
            if (!gone[t])
                for (uint32_t v : tris[t].v)
                    if (placeOf[v] == s.to) there.push_back(v);
        std::sort(there.begin(), there.end());
        there.erase(std::unique(there.begin(), there.end()), there.end());
        // where the picture of triangle t, whose corner k is at s.from, has the place s.to on the triangle's plane
        const auto goesOn = [&](uint32_t t, int k, double uv[2]) {
            const Vertex &x = vertices[tris[t].v[k]], &y = vertices[tris[t].v[(k + 1) % 3]], &z = vertices[tris[t].v[(k + 2) % 3]];
            const uint32_t a = s.from, b = placeOf[tris[t].v[(k + 1) % 3]], c = placeOf[tris[t].v[(k + 2) % 3]];
            const V3 n = normal(a, b, c);
            const double l = std::max(Dot(n, n), 1e-30), u1 = Dot(normal(s.to, c, a), n) / l, u2 = Dot(normal(s.to, a, b), n) / l;
            for (int i = 0; i < 2; i++) uv[i] = x.uv[i] + u1 * (y.uv[i] - x.uv[i]) + u2 * (z.uv[i] - x.uv[i]);
        };
        const auto pickFor = [&](uint32_t v) -> const Pick& {
            for (const Pick& p : picks)
                if (p.was == v) return p;
            Pick pick{ v, ~0u, vertices[v] };
            const Vertex& was = vertices[v];
            double best = 1e30;
            for (uint32_t c : there)
            {
                if (std::none_of(along.begin(), along.end(), [&](const auto& e) { return sameCorner(e.first, v) && sameCorner(e.second, c); })) continue;
                const Vertex& x = vertices[c];
                const double du = x.uv[0] - was.uv[0], dv = x.uv[1] - was.uv[1];
                const double score = 4 * (du * du + dv * dv) + 1 - (x.n[0] * was.n[0] + x.n[1] * was.n[1] + x.n[2] * was.n[2]);
                if (score < best) best = score, pick.is = c;
            }
            if (pick.is == ~0u)
            {
                double most = -1, uv[2] = { was.uv[0], was.uv[1] };
                for (uint32_t t : around[s.from]) // (the biggest triangle's picture)
                    for (int k = 0; k < 3 && !gone[t]; k++)
                        if (tris[t].v[k] == v)
                        {
                            const V3 n = normal(placeOf[tris[t].v[0]], placeOf[tris[t].v[1]], placeOf[tris[t].v[2]]);
                            if (Dot(n, n) > most) most = Dot(n, n), goesOn(t, k, uv);
                        }
                for (int i = 0; i < 2; i++) pick.made.uv[i] = float(uv[i]);
                for (size_t i = 0; i < 3; i++) pick.made.p[i] = float(at[s.to][i]);
            }
            return picks.emplace_back(pick);
        };
        bool bad = false;
        double looks = 0; // what the step does to the shading and to the picture, as the metres that would be as bad, squared
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            const uint32_t p[3] = { placeOf[tris[t].v[0]], placeOf[tris[t].v[1]], placeOf[tris[t].v[2]] };
            if (p[0] == s.to || p[1] == s.to || p[2] == s.to) continue;
            const int k = p[0] == s.from ? 0 : p[1] == s.from ? 1 : 2;
            const uint32_t b = p[(k + 1) % 3], c = p[(k + 2) % 3];
            const Pick& pick = pickFor(tris[t].v[k]);
            const Vertex &v = vertices[tris[t].v[k]], &to = pick.is == ~0u ? pick.made : vertices[pick.is], &y = vertices[tris[t].v[(k + 1) % 3]], &z = vertices[tris[t].v[(k + 2) % 3]];
            // no triangle may turn over
            const V3 was = normal(p[k], b, c), is = normal(s.to, b, c);
            const double lw = std::sqrt(Dot(was, was)), li = std::sqrt(Dot(is, is)), same = Dot(was, is);
            if (strict && same <= 0.2 * lw * li) { bad = true; break; }
            // nor in the picture
            const double uv = uvArea(v, y, z);
            if (strict && uv * uvArea(to, y, z) < 0) { bad = true; break; }
            if (s.known) continue;
            double off = 1e-4 * ((1 - same / std::max(lw * li, 1e-30)) + std::max(0.0, 1.0 - v.n[0] * to.n[0] - v.n[1] * to.n[1] - v.n[2] * to.n[2]));
            if (std::fabs(uv) > 1e-12)
            {
                double should[2];
                goesOn(t, k, should);
                const double du = should[0] - to.uv[0], dv = should[1] - to.uv[1];
                off += std::min((du * du + dv * dv) * lw / std::fabs(uv), 0.01);
            }
            looks += off * std::max(lw, li) * tris[t].weight;
        }
        if (bad)
        {
            refused.push_back(s);
            continue;
        }
        if (!s.known && looks > 0)
        {
            s.cost += looks, s.known = true;
            steps.push(s); // (its turn may be later)
            continue;
        }
        for (uint32_t t : around[s.from])
        {
            if (gone[t]) continue;
            bool flat = false;
            for (uint32_t v : tris[t].v) flat |= placeOf[v] == s.to;
            if (flat) { gone[t] = 1, left--, pieces[pieceOf[top(s.from)]].left--; continue; }
            for (uint32_t& v : tris[t].v)
                if (placeOf[v] == s.from)
                {
                    Pick& pick = picks[size_t(&pickFor(v) - picks.data())];
                    if (pick.is == ~0u)
                    {
                        const uint32_t mesh = meshOf[v];
                        pick.is = uint32_t(vertices.size()), vertices.push_back(pick.made), meshOf.push_back(mesh), placeOf.push_back(s.to);
                    }
                    v = pick.is;
                }
            around[s.to].push_back(t);
        }
        around[s.from] = {};
        for (int i = 0; i < 10; i++) quadric[s.to].q[i] += quadric[s.from].q[i];
        stamp[s.from]++, stamp[s.to]++;
        auto& list = around[s.to];
        std::erase_if(list, [&](uint32_t t) { return gone[t] != 0; });
        nearest.clear();
        for (uint32_t t : list)
            for (uint32_t v : tris[t].v)
                if (placeOf[v] != s.to) nearest.push_back(placeOf[v]);
        std::sort(nearest.begin(), nearest.end());
        nearest.erase(std::unique(nearest.begin(), nearest.end()), nearest.end());
        for (uint32_t n : nearest)
            offer(n, s.to);
    }
    for (Mesh& m : meshes) m.indices.clear(), m.weight.clear();
    std::vector<uint32_t> number(vertices.size());
    for (size_t i = 0; i < number.size(); i++)
        if (i < places.of.size()) number[i] = uint32_t(i) - firstOf[meshOf[i]];
        else number[i] = uint32_t(meshes[meshOf[i]].vertices.size()), meshes[meshOf[i]].vertices.push_back(vertices[i]);
    for (size_t t = 0; t < tris.size(); t++)
        if (!gone[t])
        {
            Mesh& m = meshes[meshOf[tris[t].v[0]]];
            for (uint32_t v : tris[t].v) m.indices.push_back(number[v]);
            m.weight.push_back(tris[t].weight);
        }
}
void Simplify(Mesh& mesh, size_t target)
{
    std::vector<Mesh> one{ std::move(mesh) };
    Simplify(one, target);
    mesh = std::move(one[0]);
}
}
