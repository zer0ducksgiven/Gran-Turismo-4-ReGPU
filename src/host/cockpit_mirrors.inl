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
    float bend = 0;            // 1 / its radius
    V3 across, up;             // its own ways, and its edge by them (a door's: the car's side is drawn on it, within that)
    std::vector<std::array<float, 2>> edge;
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
    static V3 set;
    static const void* of = nullptr;
    static ULONGLONG last = 0, nearAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (last && now == last && of == car) // (a VR pair's other eye: one setting for both)
        return set;
    const float t = float(now - last) / 1000.0f;
    last = now;
    const V3 off = eye - set;
    if (Dot(off, off) < 0.10f * 0.10f) // (elsewhere for a second: he sits there now)
        nearAt = now;
    if (of != car || t >= 0.5f || (!follow && now - nearAt > 1000 && !MultiviewVr()))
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
        float side_ = -10; // (how far out of straight back the car's side comes, from the glass' inner edge)
        for (size_t q = 0; q < g_ownCar.size() && door != 0; q++)
            for (const dash::CarPoint& v : g_ownCar[q].points)
                if (const float back = v.p[2] - mid.z; back > 0.5f && v.p[1] > mid.y - 0.12f * back - 0.10f && v.p[1] < mid.y + 0.05f)
                    side_ = std::max(side_, (door * (v.p[0] - mid.x) + (hi.x - lo.x) * 0.5f) / back);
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
        const V3 pivot = mid - n * (door != 0 ? 0.004f : 0.028f);
        V3 axis = Cross(n, want);
        const float s = std::sqrt(Dot(axis, axis)), most = (door != 0 ? 15.0f : 50.0f) * kPi / 180;
        const float a = std::min(std::atan2(s, Dot(n, want)), most), c = std::cos(a), d = std::sin(a);
        axis = s > 1e-5f ? axis * (1 / s) : V3{ 0, 1, 0 };
        const auto turn = [&](V3 v) { return v * c + Cross(axis, v) * d + axis * (Dot(axis, v) * (1 - c)); };
        const V3 x = turn({ 1, 0, 0 }), y = turn({ 0, 1, 0 }), z = turn({ 0, 0, 1 });
        const V3 at = pivot - (x * pivot.x + y * pivot.y + z * pivot.z);
        const float place[3] = { at.x, at.y, at.z };
        Rows(t.at, x, y, z, place);
        t.set = true, t.eye = eye, t.normal = turn(n), t.middle = pivot + turn(mid - pivot), t.bend = door != 0 ? kBend : 0.0f;
        t.across = turn({ 1, 0, 0 }), t.across = Unit(t.across - t.normal * Dot(t.across, t.normal)), t.up = Unit(Cross(t.normal, t.across));
        t.told[0] = a * 180 / kPi, t.told[1] = std::atan2(s, Dot(n, want)) * 180 / kPi, t.told[2] = out * 180 / kPi, t.told[3] = edge * 180 / kPi;
        t.edge.clear();
        if (door != 0 && from.vertices.size() >= 37) // (its last 36 points: its edge, all round)
            for (size_t i = from.vertices.size() - 36; i < from.vertices.size(); i++)
            {
                const float* p = from.vertices[i].p;
                const V3 off = pivot + turn(V3{ p[0], p[1], p[2] } - pivot) - t.middle;
                t.edge.push_back({ Dot(off, t.across), Dot(off, t.up) });
            }
        mirrors::Wanted();
    }
}

// from: the glass' piece, its points in the car (metres)
static bool GlassPart(std::vector<dash::Part>& out, const ownwheel::Piece& from, const MirrorTurn& t)
{
    if (!t.set || from.vertices.empty() || g_figure.size() + from.vertices.size() * 40 + from.indices.size() * 2 + 32 > (3u << 20))
        return false;
    dash::Part q;
    q.mesh = dash::kFigureAt + uint32_t(g_figure.size()), q.verts = uint32_t(from.vertices.size()), q.indices = uint32_t(from.indices.size());
    size_t at = g_figure.size();
    g_figure.resize(at + from.vertices.size() * 40);
    static const bool all = std::getenv("GT4_MIRROR_ALL") != nullptr; // (tests: the whole picture on every glass)
    for (const ownwheel::Vertex& v : from.vertices)
    {
        const auto row = [&](int k) { return t.at[k][0] * v.p[0] + t.at[k][1] * v.p[1] + t.at[k][2] * v.p[2] + t.at[k][3]; };
        const V3 p{ row(0), row(1), row(2) }, off = p - t.middle, n = Unit(t.normal + (off - t.normal * Dot(off, t.normal)) * t.bend), d = Unit(p - t.eye);
        V3 r = d - n * (2 * Dot(d, n));
        // (the world behind was drawn from the driver's place, not the glass': where this ray meets the road, or 14 m on, from there)
        r = r * (1 / std::max(r.z, 0.05f));
        const float reach = r.y < -1e-3f ? std::min(14.0f, std::max(p.y, 0.3f) / -r.y) : 14.0f;
        r = p + r * reach - g_car.eye;
        const float back = std::max(r.z, 0.05f);
        const float x = all ? off.x / 0.1f : std::clamp(r.x / back / mirrors::kTanX, -0.985f, 0.985f);
        const float y = all ? off.y / 0.04f : std::clamp((r.y / back + kDown) / mirrors::kTanY, -0.97f, 0.97f);
        const float w[6] = { p.x, p.y, p.z, (mirrors::kLeft + mirrors::kWide * (0.5f + 0.5f * x)) / 1024.0f, (mirrors::kTop + mirrors::kHigh * (0.5f - 0.5f * y)) / 1024.0f, 1 };
        const int32_t full[4] = { 128, 128, 128, 128 };
        std::memcpy(g_figure.data() + at, w, 24), std::memcpy(g_figure.data() + at + 24, full, 16), at += 40;
    }
    q.index = dash::kFigureAt + uint32_t(g_figure.size());
    const uint8_t* ix = reinterpret_cast<const uint8_t*>(from.indices.data());
    g_figure.insert(g_figure.end(), ix, ix + from.indices.size() * 2);
    g_figure.resize((g_figure.size() + 15) & ~size_t(15));
    q.at[0][0] = q.at[1][1] = q.at[2][2] = 1;
    q.cabin = q.mirror = true, q.own = 0.92f;
    out.push_back(q);
    return true;
}

// The car's own side as a door mirror shows it: GT4's pieces of the body (OwnCar), each point where on the glass it is seen, cut
// off at the glass' edge, a hair before it (the farther the car's point, the nearer the glass)
struct Seen { V3 at; float x, y, close; float s, t, c[4]; }; // at: in the car; x, y: on the glass; close: 1 at the glass .. 0 far away
static void SeenAt(Seen& s, const MirrorTurn& t, float eyeOut)
{
    // (a flat glass would show it behind the glass; its bend moves that place: a few steps, each half way)
    s.x = s.y = 0;
    for (int step = 0; step < 6; step++)
    {
        const float bx = std::clamp(s.x, -0.2f, 0.2f), by = std::clamp(s.y, -0.2f, 0.2f);
        const V3 at = t.middle + t.across * bx + t.up * by, n = Unit(t.normal + (at - t.middle) * t.bend);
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
    o.s = a.s + (b.s - a.s) * f, o.t = a.t + (b.t - a.t) * f;
    for (int k = 0; k < 4; k++)
        o.c[k] = a.c[k] + (b.c[k] - a.c[k]) * f;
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
static void FlankParts(std::vector<dash::Part>& out, const MirrorTurn& t)
{
    if (!t.set || t.edge.size() < 3)
        return;
    const float eyeOut = Dot(t.eye - t.middle, t.normal);
    if (eyeOut < 0.05f)
        return;
    float area = 0, lo[2] = { 1, 1 }, hi[2] = { -1, -1 };
    for (size_t i = 0; i < t.edge.size(); i++)
    {
        const auto &a = t.edge[i], &b = t.edge[(i + 1) % t.edge.size()];
        area += a[0] * b[1] - b[0] * a[1];
        for (int c = 0; c < 2; c++)
            lo[c] = std::min(lo[c], a[size_t(c)] - 0.02f), hi[c] = std::max(hi[c], a[size_t(c)] + 0.02f);
    }
    const float round = area < 0 ? -1.0f : 1.0f;
    static std::vector<uint8_t> points;
    static std::vector<uint16_t> order;
    static std::vector<Seen> poly, first;
    struct Todo { Seen v[3]; int deep; };
    float reach = -1; // how far out on the glass it is seen
    static std::vector<Todo> todo;
    for (size_t k = 0; k < g_ownCar.size(); k++)
    {
        static const char* one = std::getenv("GT4_MIRROR_ONE"); // (tests: this piece alone)
        if (one && size_t(std::atoi(one)) != k)
            continue;
        const dash::CarPiece& from = g_ownCar[k];
        points.clear(), order.clear();
        const auto put = [&](const Seen* v) {
            poly.assign(v, v + 3);
            for (size_t e = 0; e < t.edge.size() && poly.size() >= 3; e++)
            {
                const auto &g = t.edge[e], &h = t.edge[(e + 1) % t.edge.size()];
                Cut(poly, [&](const Seen& s) { return round * ((h[0] - g[0]) * (s.y - g[1]) - (h[1] - g[1]) * (s.x - g[0])); });
            }
            if (poly.size() < 3 || points.size() / 40 + poly.size() > 65000)
                return;
            for (const Seen& v : poly)
                reach = std::max(reach, t.middle.x > 0 ? v.x : -v.x);
            const uint16_t start = uint16_t(points.size() / 40);
            for (const Seen& s : poly)
            {
                const V3 at = t.middle + t.across * s.x + t.up * s.y + t.normal * (0.0005f + 0.0018f * s.close + (from.over ? 0.00003f : 0.0f));
                const float w[6] = { at.x, at.y, at.z, s.s, s.t, 1 };
                const int32_t c[4] = { int32_t(s.c[0]), int32_t(s.c[1]), int32_t(s.c[2]), int32_t(s.c[3]) };
                points.insert(points.end(), reinterpret_cast<const uint8_t*>(w), reinterpret_cast<const uint8_t*>(w) + 24);
                points.insert(points.end(), reinterpret_cast<const uint8_t*>(c), reinterpret_cast<const uint8_t*>(c) + 16);
            }
            for (size_t i = 1; i + 1 < poly.size(); i++)
                order.push_back(start), order.push_back(uint16_t(start + i)), order.push_back(uint16_t(start + i + 1));
        };
        for (size_t i = 0; i + 2 < from.order.size(); i += 3)
        {
            first.clear();
            bool any = false, away = from.oneSided;
            for (int c = 0; c < 3; c++)
            {
                const dash::CarPoint& v = from.points[from.order[i + size_t(c)]];
                Seen s{ { v.p[0], v.p[1], v.p[2] }, 0, 0, 0, v.s, v.t, { float(v.c[0]), float(v.c[1]), float(v.c[2]), float(v.c[3]) } };
                any = any || Dot(s.at - t.middle, t.normal) > 0.10f;
                away = away && Dot(t.middle - s.at, V3{ v.n[0], v.n[1], v.n[2] }) < 0;
                first.push_back(s);
            }
            if (!any || away)
                continue;
            Cut(first, [&](const Seen& s) { return Dot(s.at - t.middle, t.normal) - 0.10f; });
            for (Seen& s : first)
                SeenAt(s, t, eyeOut);
            todo.clear();
            for (size_t n = 1; n + 1 < first.size(); n++)
                todo.push_back({ { first[0], first[n], first[n + 1] }, 0 });
            while (!todo.empty())
            {
                const Todo q = todo.back();
                todo.pop_back();
                const auto all = [&](auto f) { return f(q.v[0]) && f(q.v[1]) && f(q.v[2]); };
                if (all([&](const Seen& s) { return s.x < lo[0]; }) || all([&](const Seen& s) { return s.x > hi[0]; }) || all([&](const Seen& s) { return s.y < lo[1]; }) || all([&](const Seen& s) { return s.y > hi[1]; }))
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
                SeenAt(m, t, eyeOut);
                todo.push_back({ { a, m, c }, q.deep + 1 }), todo.push_back({ { m, b, c }, q.deep + 1 });
            }
        }
        if (order.empty() || g_figure.size() + points.size() + order.size() * 2 + 32 > (3u << 20))
            continue;
        dash::Part p;
        p.mesh = dash::kFigureAt + uint32_t(g_figure.size()), p.verts = uint32_t(points.size() / 40), p.indices = uint32_t(order.size());
        g_figure.insert(g_figure.end(), points.begin(), points.end());
        p.index = dash::kFigureAt + uint32_t(g_figure.size());
        g_figure.insert(g_figure.end(), reinterpret_cast<const uint8_t*>(order.data()), reinterpret_cast<const uint8_t*>(order.data()) + order.size() * 2);
        g_figure.resize((g_figure.size() + 15) & ~size_t(15));
        p.at[0][0] = p.at[1][1] = p.at[2][2] = 1;
        p.cabin = p.door = true, p.own = 0.92f, p.car = int(k);
        out.push_back(p);
    }
    if (!g_ownCar.empty())
    {
        // (of what of the glass is seen: it lies in its housing, whose lip hides its inner edge from the seat)
        const float wide = hi[0] - lo[0] - 0.04f, hid = std::clamp(0.018f * std::fabs(Dot(t.eye - t.middle, t.across)) / eyeOut, 0.0f, wide * 0.4f);
        g_ownSeen[t.middle.x > 0] = std::clamp((reach + wide / 2 - hid) / (wide - hid), 0.0f, 1.0f);
    }
    if (static const bool trace = std::getenv("GT4_MIRROR_CAR") != nullptr; trace)
        if (static int told[2] = {}; told[t.middle.x > 0]++ % 300 == 200)
            Log("mirror car: door %c own %.2f of the glass, %.3f wide, turned %.1f of %.1f degrees, out %.1f, side %.1f", t.middle.x > 0 ? 'r' : 'l', (reach + (hi[0] - lo[0] - 0.04f) / 2) / (hi[0] - lo[0] - 0.04f), hi[0] - lo[0] - 0.04f, t.told[0], t.told[1], t.told[2], t.told[3]);
}
