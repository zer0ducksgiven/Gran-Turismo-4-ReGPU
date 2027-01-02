// The cockpit view's mirrors (cockpit_dash.cpp): each is turned to where this driver sees the road behind in it, by the law of
// reflection (a door's: its pane alone, in a housing that stands still; the inner one, housing and glass, about its joint); and its glass shows of the world behind (hal/mirrors.h) what it then reflects to this eye.
// cockpit_mirrors = on: set for the driver as he sits (as one sets one's mirrors): moving the head changes what they show, as
// real ones do. = follow: they turn with the head.
constexpr float kDown = 0.036f; // GT4's driver's camera looks down this much (tangent)
struct MirrorTurn
{
    bool set = false;
    float at[3][4] = {};       // its pieces' place in the car
    V3 eye, normal, middle;    // this eye, the glass as it is turned
    V3 aim;                    // and the way it reflects by: its normal, or beyond it where its housing holds it short of its aim
    float bend = 0;            // 1 / its radius
    V3 across, up;             // its own ways, and its edge by them (a door's: the car's side is drawn on it, within that)
    std::vector<std::array<float, 2>> edge;
    uint32_t serial = 0;       // another number when it has turned
    const void* of = nullptr;  // the cabin it is in
    float told[4] = {}; // (tests)
};
static MirrorTurn g_mirrorTurn[3]; // left, right, inner
static float g_ownSeen[2] = { -1, -1 }; // how much of the left and right door mirror's glass the car itself took last (-1: not known)
static MirrorTurn& TurnOf(char which) { return g_mirrorTurn[which == 'l' ? 0 : which == 'r' ? 1 : 2]; }

// The eye the mirrors are set for: where it mostly is, or (follow) where it is, a moment after
static V3 MirrorEye(V3 eye, const void* car, bool follow)
{
    static V3 before = eye; // (VR's eyes take turns: between them)
    eye = (eye + std::exchange(before, eye)) * 0.5f;
    if (!follow && !MultiviewVr()) // (set for where he sits: not for each sway of his head)
    {
        float moved[3];
        SeatMoved(moved);
        const V3 sits = g_car.eye + V3{ moved[0], moved[1], -moved[2] }, sway = eye - sits;
        if (Dot(sway, sway) < 0.12f * 0.12f)
            eye = sits;
    }
    static V3 set;
    static const void* of = nullptr;
    static ULONGLONG last = 0, nearAt = 0, cameAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (of != car) // (the first second in a car: the eye may still be on its way there, and a mirror set by that showed the road for a while)
        cameAt = now;
    if (last && now == last && of == car) // (a VR pair's other eye: one setting for both)
        return set;
    const float t = float(now - last) / 1000.0f;
    last = now;
    const V3 off = eye - set;
    if (Dot(off, off) < 0.10f * 0.10f) // (elsewhere for a second: he sits there now)
        nearAt = now;
    if (of != car || t >= 0.5f || (!follow && !MultiviewVr() && now - cameAt < 1000) || (!follow && now - nearAt > 1000 && !MultiviewVr()))
    {
        // (a headset's wearer sets them sitting as GT4's driver does, though they may lean just now)
        const V3 lean = eye - g_car.eye;
        set = !follow && MultiviewVr() && Dot(lean, lean) < 0.4f * 0.4f ? g_car.eye : eye;
        of = car, nearAt = now;
    }
    else
        set = set + off * (1 - std::exp(-t / (follow ? 0.12f : MultiviewVr() ? 60.0f : 6.0f)));
    return set;
}

static void TurnMirrors(const float eyeNow[3], bool turned, bool on)
{
    for (MirrorTurn& t : g_mirrorTurn)
        t.set = false;
    if (!on || !g_cabin)
        return;
    const float side = turned ? -1.0f : 1.0f;
    const V3 eye{ side * eyeNow[0], eyeNow[1], side * eyeNow[2] };
    const V3 seat = MirrorEye(eye, g_cabin.get(), GetSettings().cockpitMirrors == 2);
    for (size_t k = 0; k < g_cabin->model.pieces.size(); k++)
    {
        const ownwheel::Piece& from = g_cabin->model.pieces[k];
        if (!g_cabin->live[k].head || from.material.rfind("mirror", 0) != 0 || from.vertices.empty())
            continue;
        MirrorTurn& t = TurnOf(g_cabin->live[k].head);
        V3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f }, n;
        for (const ownwheel::Vertex& v : from.vertices)
        {
            lo = { std::min(lo.x, v.p[0]), std::min(lo.y, v.p[1]), std::min(lo.z, v.p[2]) }, hi = { std::max(hi.x, v.p[0]), std::max(hi.y, v.p[1]), std::max(hi.z, v.p[2]) };
        }
        // (its plane by its triangles: the points' normals carry their shade)
        for (size_t i = 0; i + 2 < from.indices.size(); i += 3)
        {
            const auto p = [&](size_t q) { const float* a = from.vertices[from.indices[i + q]].p; return V3{ a[0], a[1], a[2] }; };
            const V3 c = Cross(p(1) - p(0), p(2) - p(0));
            n = n + (c.z < 0 ? c * -1.0f : c);
        }
        n = Unit(n);
        V3 mid = (lo + hi) * 0.5f; // (on its plane: an uneven glass' box has its middle beside it)
        mid = mid + n * Dot(V3{ from.vertices[0].p[0], from.vertices[0].p[1], from.vertices[0].p[2] } - mid, n);
        const float door = std::fabs(mid.x) > 0.45f ? std::copysign(1.0f, mid.x) : 0.0f;
        // The inner one shows what is straight behind. A door's is set so that the car's own side fills but kOwn of it at its inner
        // edge, the rest the road beside and behind; a little rounded, so half of what it shows, either way of its middle, is the
        // glass' half as seen from here and twice its bend
        constexpr float kOwn = 0.20f, kBend = 1 / 1.3f;
        const V3 way = mid - seat;
        const float half = (hi.x - lo.x) * 0.5f * (0.9f / std::sqrt(Dot(way, way)) + 2 * kBend);
        struct Side { uint32_t shape = ~0u; const void* of = nullptr; float at = -10; };
        static Side sides[2];
        Side& known = sides[door > 0];
        const bool look = door != 0 && (known.shape != g_ownShape || known.of != g_cabin.get());
        float side_ = door != 0 && !look ? known.at : -10; // (how far out of straight back the car's side comes, from the glass' inner edge)
        for (size_t q = 0; q < g_ownCar.size() && look; q++)
            for (const dash::CarPoint& v : g_ownCar[q].points)
                if (const float back = v.p[2] - mid.z; back > 0.5f && v.p[1] > mid.y - 0.12f * back - 0.10f && v.p[1] < mid.y + 0.05f)
                    side_ = std::max(side_, (door * (v.p[0] - mid.x) + (hi.x - lo.x) * 0.5f) / back);
        if (look)
            known = { g_ownShape, g_cabin.get(), side_ };
        const float edge = side_ > -9 ? std::atan(std::clamp(side_, -0.35f, 0.25f)) : -0.05f;
        // (and as measured, while the eye is where it is set for: how much of the glass the car took the last time)
        static float mend[2] = {};
        static const void* of = nullptr;
        if (std::exchange(of, g_cabin.get()) != g_cabin.get())
            mend[0] = mend[1] = 0, g_ownSeen[0] = g_ownSeen[1] = -1;
        const int which = door > 0;
        if (float& seen = g_ownSeen[which]; door != 0 && seen >= 0)
        {
            const V3 off = eye - seat;
            if (std::fabs(seen - kOwn) > 0.02f && Dot(off, off) < 0.045f * 0.045f)
                mend[which] = std::clamp(mend[which] + (kOwn - seen) * -0.08f * half, -10.0f * kPi / 180, 10.0f * kPi / 180);
            seen = -1;
        }
        const float out = std::clamp(edge + half * (1 - 2 * kOwn) + (door != 0 ? mend[which] : 0.0f), 0.0f, 25.0f * kPi / 180);
        const V3 to = Unit(door != 0 ? V3{ door * std::tan(out), -0.045f, 1 } : V3{ 0, -0.012f, 1 });
        const V3 want = Unit(to - Unit(mid - seat));
        // from as it was made to there about its joint, no further than one turns
        // (a door's housing leaves it 2 cm for that; some are flat, a Vanquish's: there it stands still, a little before its back plate,
        // which was a black board over half of it)
        struct Hollow { const void* of = nullptr; float deep = 0; };
        static Hollow hollows[2];
        Hollow& room = hollows[door > 0];
        if (door != 0 && room.of != g_cabin.get())
        {
            room = { g_cabin.get(), 0.03f };
            const V3 wx = Unit(V3{ 1, 0, 0 } - n * n.x), wy = Cross(n, wx);
            for (size_t q = 0; q < g_cabin->model.pieces.size(); q++)
                if (const ownwheel::Piece& shell = g_cabin->model.pieces[q]; g_cabin->live[q].door && shell.material.rfind("mirror", 0) != 0)
                    for (const ownwheel::Vertex& v : shell.vertices)
                    {
                        const V3 off = V3{ v.p[0], v.p[1], v.p[2] } - mid;
                        const float across = Dot(off, wx) / std::max((hi.x - lo.x) * 0.5f, 0.01f), up = Dot(off, wy) / std::max((hi.y - lo.y) * 0.5f, 0.01f), deep = -Dot(off, n);
                        if (across * across + up * up < 0.9f * 0.9f && deep > -0.012f)
                            room.deep = std::min(room.deep, deep);
                    }
        }
        const float sinks = std::min(std::max(room.deep - 0.002f, 0.0f) / std::max((hi.x - lo.x) * 0.5f, 0.02f), 0.99f);
        if (door != 0)
            mid = mid + n * std::max(0.002f - room.deep, 0.0f);
        const V3 pivot = mid - n * (door != 0 ? 0.0f : 0.028f);
        V3 axis = Cross(n, want);
        const float s = std::sqrt(Dot(axis, axis)), most = door != 0 ? std::min(std::asin(sinks), 15.0f * kPi / 180) : 50.0f * kPi / 180;
        const float a = std::min(std::atan2(s, Dot(n, want)), most), c = std::cos(a), d = std::sin(a);
        axis = s > 1e-5f ? axis * (1 / s) : V3{ 0, 1, 0 };
        const auto turn = [&](V3 v) { return v * c + Cross(axis, v) * d + axis * (Dot(axis, v) * (1 - c)); };
        const V3 x = turn({ 1, 0, 0 }), y = turn({ 0, 1, 0 }), z = turn({ 0, 0, 1 });
        const V3 was = door != 0 ? pivot - n * std::max(0.002f - room.deep, 0.0f) : pivot; // (where the model has it)
        const V3 at = pivot - (x * was.x + y * was.y + z * was.z);
        const float place[3] = { at.x, at.y, at.z };
        float rows[3][4], most_ = 0;
        Rows(rows, x, y, z, place);
        for (int i = 0; i < 12; i++)
            most_ = std::max(most_, std::fabs(rows[i / 4][i % 4] - t.at[i / 4][i % 4]));
        const float all = std::min(std::atan2(s, Dot(n, want)), 45.0f * kPi / 180), ac = std::cos(all), ad = std::sin(all);
        const V3 aim = door != 0 ? Unit(n * ac + Cross(axis, n) * ad + axis * (Dot(axis, n) * (1 - ac))) : turn(n);
        const V3 more = aim - t.aim;
        t.set = true, t.eye = eye;
        if (t.of == g_cabin.get() && most_ < 0.0004f && Dot(more, more) < 1e-6f) // (as good as it stands: what was worked out for it holds)
        {
            mirrors::Wanted();
            continue;
        }
        std::memcpy(t.at, rows, sizeof t.at), t.of = g_cabin.get(), t.serial++;
        t.aim = aim;
        t.normal = turn(n), t.middle = pivot + turn(mid - pivot), t.bend = door != 0 ? kBend : 0.0f;
        t.across = turn({ 1, 0, 0 }), t.across = Unit(t.across - t.normal * Dot(t.across, t.normal)), t.up = Unit(Cross(t.normal, t.across));
        t.told[0] = a * 180 / kPi, t.told[1] = std::atan2(s, Dot(n, want)) * 180 / kPi, t.told[2] = out * 180 / kPi, t.told[3] = edge * 180 / kPi;
        t.edge.clear();
        if (door != 0 && from.vertices.size() >= 37) // (its last 36 points: its edge, all round)
            for (size_t i = from.vertices.size() - 36; i < from.vertices.size(); i++)
            {
                const float* p = from.vertices[i].p;
                const V3 off = pivot + turn(V3{ p[0], p[1], p[2] } - was) - t.middle;
                t.edge.push_back({ Dot(off, t.across), Dot(off, t.up) });
            }
        mirrors::Wanted();
    }
}

// The glass in triangles small enough (under a centimetre) that where the picture bends, beside a car close behind, shows no corners
struct FineGlass { std::weak_ptr<const cabin::Cabin> of; const ownwheel::Piece* from = nullptr; std::vector<V3> points; std::vector<uint16_t> order; };
static const FineGlass& FineOf(const ownwheel::Piece& from)
{
    static std::vector<FineGlass> kept;
    std::erase_if(kept, [](const FineGlass& g) { return g.of.lock() != g_cabin; });
    for (const FineGlass& g : kept)
        if (g.from == &from)
            return g;
    FineGlass& g = kept.emplace_back();
    g.of = g_cabin, g.from = &from;
    for (const ownwheel::Vertex& v : from.vertices)
        g.points.push_back({ v.p[0], v.p[1], v.p[2] });
    std::vector<std::array<uint32_t, 3>> todo;
    for (size_t i = 0; i + 2 < from.indices.size(); i += 3)
        todo.push_back({ from.indices[i], from.indices[i + 1], from.indices[i + 2] });
    std::unordered_map<uint64_t, uint32_t> halves; // (an edge is halved once for both its triangles)
    while (!todo.empty())
    {
        const std::array<uint32_t, 3> q = todo.back();
        todo.pop_back();
        int longest = 0;
        float most = 0;
        for (int e = 0; e < 3; e++)
            if (const V3 d = g.points[q[size_t(e)]] - g.points[q[size_t((e + 1) % 3)]]; Dot(d, d) > most)
                most = Dot(d, d), longest = e;
        const uint32_t a = q[size_t(longest)], b = q[size_t((longest + 1) % 3)], c = q[size_t((longest + 2) % 3)];
        if (most < 0.008f * 0.008f || g.points.size() > 6000)
        {
            for (const uint32_t n : q)
                g.order.push_back(uint16_t(n));
            continue;
        }
        const auto [at, fresh] = halves.try_emplace(uint64_t(std::min(a, b)) << 32 | std::max(a, b), uint32_t(g.points.size()));
        if (fresh)
            g.points.push_back((g.points[a] + g.points[b]) * 0.5f);
        todo.push_back({ a, at->second, c }), todo.push_back({ at->second, b, c });
    }
    return g;
}

// from: the glass' piece, its points in the car (metres)
static bool GlassPart(std::vector<dash::Part>& out, const ownwheel::Piece& from, const MirrorTurn& t)
{
    if (!t.set || from.vertices.empty())
        return false;
    const FineGlass& fine = FineOf(from);
    if (g_figure.size() + fine.points.size() * 40 + fine.order.size() * 2 + 32 > (3u << 20))
        return false;
    dash::Part q;
    q.mesh = dash::kFigureAt + uint32_t(g_figure.size()), q.verts = uint32_t(fine.points.size()), q.indices = uint32_t(fine.order.size());
    size_t at = g_figure.size();
    g_figure.resize(at + fine.points.size() * 40);
    static const bool all = std::getenv("GT4_MIRROR_ALL") != nullptr; // (tests: the whole picture on every glass)
    static std::vector<mirror_reach::Ray> rays;
    rays.clear();
    const float eye[3] = { g_car.eye.x, g_car.eye.y, g_car.eye.z }; // (the world behind was drawn from the driver's place, not the glass')
    float most = 1;
    for (const V3& v : fine.points)
    {
        const auto row = [&](int k) { return t.at[k][0] * v.x + t.at[k][1] * v.y + t.at[k][2] * v.z + t.at[k][3]; };
        const V3 p{ row(0), row(1), row(2) }, off = p - t.middle, n = Unit(t.aim + (off - t.normal * Dot(off, t.normal)) * t.bend), d = Unit(p - t.eye);
        V3 r = d - n * (2 * Dot(d, n));
        r = r * (1 / std::max(r.z, 0.05f));
        rays.push_back({ { p.x, p.y, p.z }, { r.x, r.y, 1 } });
        most = std::min(most, mirror_reach::Most(rays.back(), eye, 0.985f * mirrors::kTanX));
    }
    for (const mirror_reach::Ray& ray : rays)
    {
        const V3 p{ ray.p[0], ray.p[1], ray.p[2] }, off = p - t.middle;
        float seen[2];
        mirror_reach::Seen(ray, eye, mirror_reach::Inverse(ray, eye, g_behind.data(), int(g_behind.size()), most), seen);
        const float x = all ? off.x / 0.1f : std::clamp(seen[0] / mirrors::kTanX, -0.985f, 0.985f);
        const float y = all ? off.y / 0.04f : std::clamp((seen[1] + kDown) / mirrors::kTanY, -0.97f, 0.97f);
        const float w[6] = { p.x, p.y, p.z, (mirrors::kLeft + mirrors::kWide * (0.5f + 0.5f * x)) / 1024.0f, (mirrors::kTop + mirrors::kHigh * (0.5f - 0.5f * y)) / 1024.0f, 1 };
        const int32_t full[4] = { 128, 128, 128, 128 };
        std::memcpy(g_figure.data() + at, w, 24), std::memcpy(g_figure.data() + at + 24, full, 16), at += 40;
    }
    q.index = dash::kFigureAt + uint32_t(g_figure.size());
    const uint8_t* ix = reinterpret_cast<const uint8_t*>(fine.order.data());
    g_figure.insert(g_figure.end(), ix, ix + fine.order.size() * 2);
    g_figure.resize((g_figure.size() + 15) & ~size_t(15));
    q.at[0][0] = q.at[1][1] = q.at[2][2] = 1;
    q.cabin = q.mirror = true, q.own = 0.92f;
    out.push_back(q);
    return true;
}

// The car's own side as a door mirror shows it: GT4's pieces of the body (OwnCar), each point where on the glass it is seen, cut
// off at the glass' edge, a hair before it (the farther the car's point, the nearer the glass)
struct Seen { V3 at; float x, y, close; float w[3]; }; // at: in the car; x, y: on the glass; close: 1 at the glass .. 0 far away; w: how much of each of its triangle's points
static void SeenAt(Seen& s, const MirrorTurn& t, float eyeOut)
{
    // (a flat glass would show it behind the glass; its bend moves that place: a few steps, each half way)
    s.x = s.y = 0;
    for (int step = 0; step < 6; step++)
    {
        const float bx = std::clamp(s.x, -0.2f, 0.2f), by = std::clamp(s.y, -0.2f, 0.2f);
        const V3 at = t.middle + t.across * bx + t.up * by, n = Unit(t.aim + (at - t.middle) * t.bend);
        const V3 way = s.at - n * (2 * Dot(s.at - at, n)) - t.eye;
        const float down = std::max(-Dot(way, t.normal), eyeOut * 1.01f);
        const V3 hit = t.eye + way * (eyeOut / down) - t.middle;
        const float k = step ? 0.6f : 1.0f;
        s.x += (std::clamp(Dot(hit, t.across), -4.0f, 4.0f) - s.x) * k, s.y += (std::clamp(Dot(hit, t.up), -4.0f, 4.0f) - s.y) * k, s.close = eyeOut / down;
    }
}
static Seen Between(const Seen& a, const Seen& b, float f)
{
    Seen o;
    o.at = a.at + (b.at - a.at) * f, o.x = a.x + (b.x - a.x) * f, o.y = a.y + (b.y - a.y) * f, o.close = a.close + (b.close - a.close) * f;
    for (int k = 0; k < 3; k++)
        o.w[k] = a.w[k] + (b.w[k] - a.w[k]) * f;
    return o;
}
// What of a polygon has a value of 0 or more
template <class F>
static void Cut(std::vector<Seen>& poly, const F& value)
{
    static std::vector<Seen> next;
    next.clear();
    for (size_t k = 0; k < poly.size(); k++)
    {
        const Seen &u = poly[k], &w = poly[(k + 1) % poly.size()];
        const float du = value(u), dw = value(w);
        if (du >= 0)
            next.push_back(u);
        if ((du >= 0) != (dw >= 0))
            next.push_back(Between(u, w, du / (du - dw)));
    }
    poly.swap(next);
}
// What of a piece is seen in a door mirror, from one place: worked out once, and kept while neither the piece's shape, the mirror
// nor the eye moves. Its points are each a mix of three of the piece's, whose light and shine change with the race
struct FlankPoint { uint16_t of[3]; float w[3], at[3]; };
struct FlankPiece
{
    std::vector<FlankPoint> points;
    std::vector<uint16_t> order;
    std::vector<uint8_t> bytes; // the points as they are drawn, as OwnCar told their light the told-th time
    uint32_t told = 0;
    float reach = -1;           // how far out on the glass it is seen
    bool used = false;
};
struct Flank { V3 eye; uint32_t turn = 0; const void* of = nullptr; uint64_t last = 0; std::unordered_map<uint32_t, FlankPiece> pieces; }; // (by CarPiece::shape)
static void FlankOf(FlankPiece& made, const dash::CarPiece& from, const MirrorTurn& t, V3 eye, float eyeOut, float round, const float lo[2], const float hi[2])
{
    MirrorTurn here;
    here.eye = eye, here.normal = t.normal, here.aim = t.aim, here.middle = t.middle, here.bend = t.bend, here.across = t.across, here.up = t.up;
    static std::vector<Seen> poly, first;
    struct Todo { Seen v[3]; int deep; };
    static std::vector<Todo> todo;
    const uint16_t* corner = nullptr;
    const auto put = [&](const Seen* v) {
        poly.assign(v, v + 3);
        for (size_t e = 0; e < t.edge.size() && poly.size() >= 3; e++)
        {
            const auto &g = t.edge[e], &h = t.edge[(e + 1) % t.edge.size()];
            const auto inside = [&](const Seen& s) { return round * ((h[0] - g[0]) * (s.y - g[1]) - (h[1] - g[1]) * (s.x - g[0])); };
            if (!std::all_of(poly.begin(), poly.end(), [&](const Seen& s) { return inside(s) >= 0; }))
                Cut(poly, inside);
        }
        if (poly.size() < 3 || made.points.size() + poly.size() > 65000)
            return;
        const uint16_t start = uint16_t(made.points.size());
        for (const Seen& s : poly)
        {
            made.reach = std::max(made.reach, t.middle.x > 0 ? s.x : -s.x);
            const V3 at = t.middle + t.across * s.x + t.up * s.y + t.normal * (0.0005f + 0.0018f * s.close + (from.over ? 0.00003f : 0.0f));
            made.points.push_back({ { corner[0], corner[1], corner[2] }, { s.w[0], s.w[1], s.w[2] }, { at.x, at.y, at.z } });
        }
        for (size_t i = 1; i + 1 < poly.size(); i++)
            made.order.push_back(start), made.order.push_back(uint16_t(start + i)), made.order.push_back(uint16_t(start + i + 1));
    };
    for (size_t i = 0; i + 2 < from.order.size(); i += 3)
    {
        first.clear(), corner = &from.order[i];
        // (the mirror's own housing and GT4's glass in it: a Vanquish's stood as a black board in the outer half of ours)
        if (std::all_of(corner, corner + 3, [&](uint16_t n) {
                const float* q = from.points[n].p;
                const V3 off = V3{ q[0], q[1], q[2] } - t.middle;
                return std::fabs(q[0]) > std::fabs(t.middle.x) - 0.13f && Dot(off, off) < 0.3f * 0.3f;
            }))
            continue;
        bool any = false, all = true, away = from.oneSided;
        for (int c = 0; c < 3; c++)
        {
            const dash::CarPoint& v = from.points[corner[c]];
            const Seen s{ { v.p[0], v.p[1], v.p[2] }, 0, 0, 0, { c == 0 ? 1.0f : 0.0f, c == 1 ? 1.0f : 0.0f, c == 2 ? 1.0f : 0.0f } };
            const bool before = Dot(s.at - t.middle, t.normal) > 0.10f;
            any = any || before, all = all && before;
            away = away && Dot(t.middle - s.at, V3{ v.n[0], v.n[1], v.n[2] }) < 0;
            first.push_back(s);
        }
        if (!any || away)
            continue;
        if (!all)
            Cut(first, [&](const Seen& s) { return Dot(s.at - t.middle, t.normal) - 0.10f; });
        for (Seen& s : first)
            SeenAt(s, here, eyeOut);
        todo.clear();
        for (size_t n = 1; n + 1 < first.size(); n++)
            todo.push_back({ { first[0], first[n], first[n + 1] }, 0 });
        while (!todo.empty())
        {
            const Todo q = todo.back();
            todo.pop_back();
            const auto every = [&](auto f) { return f(q.v[0]) && f(q.v[1]) && f(q.v[2]); };
            if (every([&](const Seen& s) { return s.x < lo[0]; }) || every([&](const Seen& s) { return s.x > hi[0]; }) || every([&](const Seen& s) { return s.y < lo[1]; }) || every([&](const Seen& s) { return s.y > hi[1]; }))
                continue;
            // (its longest side on the glass halved, until its bend and the distance within a triangle no longer tell)
            int longest = 0;
            float most = 0;
            for (int e = 0; e < 3; e++)
            {
                const Seen &a = q.v[e], &b = q.v[(e + 1) % 3];
                if (const float l = std::hypot(a.x - b.x, a.y - b.y); l > most)
                    most = l, longest = e;
            }
            if (most < 0.02f || q.deep >= 12)
            {
                put(q.v);
                continue;
            }
            const Seen &a = q.v[longest], &b = q.v[(longest + 1) % 3], &c = q.v[(longest + 2) % 3];
            Seen m = Between(a, b, 0.5f);
            SeenAt(m, here, eyeOut);
            todo.push_back({ { a, m, c }, q.deep + 1 }), todo.push_back({ { m, b, c }, q.deep + 1 });
        }
    }
}
static void FlankParts(std::vector<dash::Part>& out, const MirrorTurn& t)
{
    if (!t.set || t.edge.size() < 3 || g_ownCar.empty())
        return;
    if (Dot(t.eye - t.middle, t.normal) < 0.05f)
        return;
    // the one kept for this eye (two: a headset's eyes take turns), or the older of them made anew
    static Flank kept[2][2];
    static uint64_t clock = 0;
    Flank(&mine)[2] = kept[t.middle.x > 0];
    const auto apart = [&](const Flank& f) { const V3 off = f.eye - t.eye; return f.of != t.of || f.turn != t.serial ? 1e9f : Dot(off, off); };
    Flank& f = apart(mine[0]) < 0.0015f * 0.0015f ? mine[0] : apart(mine[1]) < 0.0015f * 0.0015f ? mine[1] : mine[0].last < mine[1].last ? mine[0] : mine[1];
    if (apart(f) >= 0.0015f * 0.0015f)
        f.pieces.clear(), f.eye = t.eye, f.turn = t.serial, f.of = t.of;
    f.last = ++clock;
    const float eyeOut = Dot(f.eye - t.middle, t.normal);
    float area = 0, lo[2] = { 1, 1 }, hi[2] = { -1, -1 };
    for (size_t i = 0; i < t.edge.size(); i++)
    {
        const auto &a = t.edge[i], &b = t.edge[(i + 1) % t.edge.size()];
        area += a[0] * b[1] - b[0] * a[1];
        for (int c = 0; c < 2; c++)
            lo[c] = std::min(lo[c], a[size_t(c)] - 0.02f), hi[c] = std::max(hi[c], a[size_t(c)] + 0.02f);
    }
    for (auto& [shape, p] : f.pieces)
        p.used = false;
    float reach = -1; // how far out on the glass it is seen
    size_t made = 0;
    for (size_t k = 0; k < g_ownCar.size(); k++)
    {
        static const char* one = std::getenv("GT4_MIRROR_ONE"); // (tests: this piece alone)
        if (one && size_t(std::atoi(one)) != k)
            continue;
        const dash::CarPiece& from = g_ownCar[k];
        const auto [at, fresh] = f.pieces.try_emplace(from.shape);
        FlankPiece& p = at->second;
        if (fresh)
            FlankOf(p, from, t, f.eye, eyeOut, area < 0 ? -1.0f : 1.0f, lo, hi), made++;
        p.used = true, reach = std::max(reach, p.reach);
        if (p.order.empty())
            continue;
        if (fresh || p.told != g_ownTold)
        {
            p.told = g_ownTold, p.bytes.resize(p.points.size() * 40);
            uint8_t* to = p.bytes.data();
            for (const FlankPoint& q : p.points)
            {
                const dash::CarPoint &a = from.points[q.of[0]], &b = from.points[q.of[1]], &c = from.points[q.of[2]];
                const auto mix = [&](float x, float y, float z) { return x * q.w[0] + y * q.w[1] + z * q.w[2]; };
                const float w[6] = { q.at[0], q.at[1], q.at[2], mix(a.s, b.s, c.s), mix(a.t, b.t, c.t), 1 };
                int32_t colour[4];
                for (int i = 0; i < 4; i++)
                    colour[i] = int32_t(mix(float(a.c[i]), float(b.c[i]), float(c.c[i])) + 0.001f);
                std::memcpy(to, w, 24), std::memcpy(to + 24, colour, 16), to += 40;
            }
        }
        if (g_figure.size() + p.bytes.size() + p.order.size() * 2 + 32 > (3u << 20))
            continue;
        dash::Part d;
        d.mesh = dash::kFigureAt + uint32_t(g_figure.size()), d.verts = uint32_t(p.points.size()), d.indices = uint32_t(p.order.size());
        g_figure.insert(g_figure.end(), p.bytes.begin(), p.bytes.end());
        d.index = dash::kFigureAt + uint32_t(g_figure.size());
        g_figure.insert(g_figure.end(), reinterpret_cast<const uint8_t*>(p.order.data()), reinterpret_cast<const uint8_t*>(p.order.data()) + p.order.size() * 2);
        g_figure.resize((g_figure.size() + 15) & ~size_t(15));
        d.at[0][0] = d.at[1][1] = d.at[2][2] = 1;
        d.cabin = d.door = true, d.own = 0.92f, d.car = int(k);
        out.push_back(d);
    }
    std::erase_if(f.pieces, [](const auto& p) { return !p.second.used; });
    {
        // (of what of the glass is seen: it lies in its housing, whose lip hides its inner edge from the seat)
        const float wide = hi[0] - lo[0] - 0.04f, hid = std::clamp(0.018f * std::fabs(Dot(t.eye - t.middle, t.across)) / eyeOut, 0.0f, wide * 0.4f);
        g_ownSeen[t.middle.x > 0] = std::clamp((reach + wide / 2 - hid) / (wide - hid), 0.0f, 1.0f);
    }
    if (static const bool trace = std::getenv("GT4_MIRROR_CAR") != nullptr; trace)
    {
        static size_t fresh[2] = {}, calls[2] = {};
        const int door = t.middle.x > 0;
        fresh[door] += made;
        if (++calls[door] % 300 == 200)
        {
            size_t points = 0, drawn = 0;
            for (const auto& [shape, p] : f.pieces)
                points += p.points.size(), drawn += !p.order.empty();
            Log("mirror car: door %c own %.2f of the glass, %.3f wide, turned %.1f of %.1f degrees, out %.1f, side %.1f; %zu of %zu pieces seen, %zu points, %.2f made anew a picture", door ? 'r' : 'l',
                (reach + (hi[0] - lo[0] - 0.04f) / 2) / (hi[0] - lo[0] - 0.04f), hi[0] - lo[0] - 0.04f, t.told[0], t.told[1], t.told[2], t.told[3], drawn, g_ownCar.size(), points, double(fresh[door]) / 300);
            fresh[door] = 0;
        }
    }
}
