// The driver's arms in a closed car (included by cockpit_dash.cpp): GT4 draws only a flat black figure there, so these are
// ours. Sleeves and gloves made here once; each picture the shoulders stand where the car's eye says the driver sits, each hand
// holds the rim, and a two-bone reach (shoulder, elbow, wrist) bends the arm to it. The hands keep hold as the wheel turns, and
// past each one's comfortable reach it lets go and takes the rim again further round, one hand at a time (hand over hand), so a
// wheel turned 900 degrees is followed all the way; near the middle they come back to a quarter to three. A cabin's ini may
// move the shoulders (arms = <wider> <higher> <further back> [<arm length scale>]) or leave the arms out (arms = off).
// The motion is ours, made from first principles and from watching drivers; the arms are GT4's own driver's (the folder driver:
// taken from the player's disc), or plain ones of ours where that is missing.

// --- the meshes
struct Ring { V3 p, side; float w, h; }; // a section: its middle, which way it is wide, half its width and half its height
// a skin over sections, closed and rounded at both ends; its normals from its own triangles
static void Skin(Mesh& m, const std::vector<Ring>& line, int around = 16, bool rounded = true)
{
    std::vector<Ring> r;
    const int n = int(line.size());
    const auto way = [&](int k) { return Unit(line[size_t(std::min(k + 1, n - 1))].p - line[size_t(std::max(k - 1, 0))].p); };
    const auto cap = [&](int k, float sign) {
        constexpr int kCap = 4;
        for (int c = 0; c < kCap; c++)
        {
            const float t = float(sign < 0 ? kCap - c : c + 1) / kCap * kPi / 2, big = std::max(std::cos(t), 0.02f);
            Ring q = line[size_t(k)];
            q.p = q.p + way(k) * (sign * std::sin(t) * std::min(q.w, q.h)), q.w *= big, q.h *= big;
            r.push_back(q);
        }
    };
    if (rounded)
        cap(0, -1);
    r.insert(r.end(), line.begin(), line.end());
    if (rounded)
        cap(n - 1, 1);
    const int from = int(m.v.size()), rings = int(r.size());
    for (int k = 0; k < rings; k++)
    {
        const V3 along = Unit(r[size_t(std::min(k + 1, rings - 1))].p - r[size_t(std::max(k - 1, 0))].p);
        const V3 side = Unit(r[size_t(k)].side - along * Dot(r[size_t(k)].side, along)), up = Cross(along, side);
        for (int c = 0; c < around; c++)
        {
            const float a = 2 * kPi * float(c) / float(around);
            m.v.push_back({ r[size_t(k)].p + side * (std::cos(a) * r[size_t(k)].w) + up * (std::sin(a) * r[size_t(k)].h), 0, 0, {} });
        }
    }
    const size_t first = m.i.size();
    for (int k = 0; k + 1 < rings; k++)
        for (int c = 0; c < around; c++)
        {
            const int q0 = from + k * around + c, q1 = from + k * around + (c + 1) % around, q2 = q0 + around, q3 = q1 + around;
            for (const int i : { q0, q1, q2, q1, q3, q2 })
                m.i.push_back(uint16_t(i));
        }
    for (size_t i = first; i + 2 < m.i.size(); i += 3)
    {
        Vertex &a = m.v[m.i[i]], &b = m.v[m.i[i + 1]], &c = m.v[m.i[i + 2]];
        const V3 f = Cross(b.p - a.p, c.p - a.p);
        a.n = a.n + f, b.n = b.n + f, c.n = c.n + f;
    }
    for (size_t k = size_t(from); k < m.v.size(); k++)
        m.v[k].n = Unit(m.v[k].n);
}
// A sleeve along y, 0 to 1 (its length is stretched, its thickness in metres), with a few folds of its cloth
static Mesh Sleeve(float r0, float r1, float folds)
{
    Mesh m;
    std::vector<Ring> line;
    constexpr int kSteps = 30;
    for (int s = 0; s <= kSteps; s++)
    {
        const float t = float(s) / kSteps, r = r0 + (r1 - r0) * t;
        const float fold = folds * (std::sin(t * 31) * 0.6f + std::sin(t * 53 + 1.7f) * 0.4f) * (0.35f + std::fabs(2 * t - 1));
        line.push_back({ { 0, t, 0 }, { 1, 0, 0 }, r + fold, (r + fold) * 0.92f });
    }
    Skin(m, line, 20, false);
    return m;
}
// A left hand closed round the rim: the rim along x (the thumb's end +), z from the rim to the wrist, y out of the back of the
// hand. The palm lies on the rim's outside, the fingers go over its far side and curl in again, the thumb closes on the inside.
constexpr float kPalm = 0.088f; // from the rim's middle to the wrist
static Mesh Glove(bool right)
{
    Mesh m;
    const V3 X{ 1, 0, 0 };
    // the hand from the wrist to its knuckles
    Skin(m, { { { 0.000f, 0.010f, 0.094f }, X, 0.027f, 0.019f }, { { 0.000f, 0.012f, 0.078f }, X, 0.031f, 0.020f }, { { 0.001f, 0.017f, 0.055f }, X, 0.038f, 0.019f },
              { { 0.001f, 0.023f, 0.030f }, X, 0.041f, 0.016f }, { { 0.000f, 0.028f, 0.008f }, X, 0.041f, 0.013f }, { { 0.000f, 0.029f, -0.004f }, X, 0.039f, 0.010f } }, 22);
    // the ball of the thumb
    Skin(m, { { { 0.016f, 0.004f, 0.074f }, X, 0.014f, 0.013f }, { { 0.028f, 0.000f, 0.052f }, X, 0.016f, 0.015f }, { { 0.036f, -0.007f, 0.036f }, X, 0.013f, 0.012f } });
    // the fingers, the little one first
    const float at[4] = { -0.031f, -0.0105f, 0.0105f, 0.031f }, thick[4] = { 0.0088f, 0.0100f, 0.0104f, 0.0100f }, end[4] = { -165, -185, -190, -178 };
    for (int f = 0; f < 4; f++)
    {
        std::vector<Ring> line;
        for (int s = 0; s <= 16; s++)
        {
            const float t = float(s) / 16, a = (82 + (end[f] - 82) * t) * kPi / 180; // (90: the back of the hand; 0 would be the wrist, -180 the inside)
            const float r = 0.0265f + 0.0035f * std::cos(3 * (a - 0.4f)) * (t < 0.9f ? 1.0f : 0.5f), w = thick[f] * (1.05f - 0.22f * t);
            // from the knuckles over the far side (-z) to the inside (-y), then back towards the palm
            line.push_back({ { at[f] * (1 - 0.10f * t), r * std::sin(a + (90 - 82) * kPi / 180), -r * std::cos(a) }, X, w, w * 0.95f });
        }
        Skin(m, line, 12);
    }
    // the thumb, over the inside of the rim and along it
    Skin(m, { { { 0.034f, -0.006f, 0.040f }, X, 0.0120f, 0.0120f }, { { 0.043f, -0.016f, 0.026f }, X, 0.0115f, 0.0110f }, { { 0.053f, -0.024f, 0.013f }, X, 0.0108f, 0.0100f },
              { { 0.063f, -0.025f, 0.002f }, X, 0.0100f, 0.0090f } }, 12);
    if (right)
    {
        for (Vertex& v : m.v)
            v.p.x = -v.p.x, v.n.x = -v.n.x;
        for (size_t k = 0; k + 2 < m.i.size(); k += 3)
            std::swap(m.i[k + 1], m.i[k + 2]);
    }
    return m;
}

void MakeArmMeshes()
{
    Mesh ball, cuff;
    Skin(ball, { { { 0, -0.02f, 0 }, { 1, 0, 0 }, 1, 1 }, { { 0, 0.02f, 0 }, { 1, 0, 0 }, 1, 1 } }, 20);
    // the glove's cuff, over the sleeve's end: along y, metres
    Skin(cuff, { { { 0, -0.050f, 0 }, { 1, 0, 0 }, 0.0385f, 0.0350f }, { { 0, -0.030f, 0 }, { 1, 0, 0 }, 0.0370f, 0.0330f }, { { 0, -0.008f, 0 }, { 1, 0, 0 }, 0.0310f, 0.0250f }, { { 0, 0.008f, 0 }, { 1, 0, 0 }, 0.0285f, 0.0215f } }, 20);
    Keep(kUpper, Sleeve(0.054f, 0.045f, 0.0012f)), Keep(kFore, Sleeve(0.045f, 0.031f, 0.0012f)), Keep(kBall, ball), Keep(kCuff, cuff);
    Keep(kGloveL, Glove(false)), Keep(kGloveR, Glove(true));
}

// --- the hands on the rim. Angles round the wheel (degrees) as the driver sees it: 0 at the top, + to the left; turn + left.
struct Hand
{
    float on = 0;        // holding: where on the wheel (the wheel's own angle), so where it is now is on + turn
    bool holding = true;
    float from = 0, to = 0, t = 0, take = 0; // moving: from this place (as it is round the car) to `to` on the wheel, t of take seconds
    float home = 0, lo = 0, hi = 0;          // where it rests, and how far round it reaches while holding
};
struct Arms
{
    Hand h[2]; // left, right
    float turn = 0;
    bool set = false;
    ULONGLONG still = 0; // when a hand last took hold anew
    const void* car = nullptr;
} g_arms;

// Step the hands to the wheel's turn now (degrees), dt seconds on
static void StepHands(float turn, float dt)
{
    Arms& A = g_arms;
    if (!A.set)
    {
        A.h[0] = { 80, true, 0, 0, 0, 0, 80, -35, 165 };
        A.h[1] = { -80, true, 0, 0, 0, 0, -80, -165, 35 };
        for (Hand& h : A.h)
            h.on = h.home - turn;
        A.turn = turn, A.set = true;
    }
    const float moved = turn - A.turn;
    A.turn = turn;
    const ULONGLONG now = GetTickCount64();
    for (int k = 0; k < 2; k++)
    {
        Hand& h = A.h[k];
        Hand& o = A.h[1 - k];
        if (!h.holding)
        {
            h.t += dt;
            if (h.t >= h.take)
                h.holding = true, h.on = h.to, A.still = now;
            continue;
        }
        const float at = h.on + turn;
        const bool over = at > h.hi - 0.5f, under = at < h.lo + 0.5f; // (at its limit, sliding there, counts too)
        if (over || under)
        {
            const float limit = over ? h.hi : h.lo, way = over ? 1.0f : -1.0f;
            // let go and take the rim again on its own side, a little back from where it rests (the other hand holding meanwhile)
            const float target = std::clamp(h.home - way * 15.0f, h.lo + 8, h.hi - 8);
            if (o.holding && std::fabs(target - limit) > 30)
            {
                h.holding = false, h.from = at, h.to = target - turn, h.t = 0, h.take = 0.24f + std::fabs(target - at) / 700.0f;
                continue;
            }
            h.on = limit - turn; // (no room yet: it slides on the rim)
            continue;
        }
        // near the middle and still, the hands go back to where they rest, one at a time
        if (std::fabs(turn) < 25 && std::fabs(moved) < 0.6f && o.holding && now - A.still > 350 && std::fabs(at - h.home) > 30 && (k == 0 || std::fabs(o.on + turn - o.home) <= 30))
        {
            h.holding = false, h.from = at, h.to = h.home - turn, h.t = 0, h.take = 0.30f + std::fabs(h.home - at) / 600.0f;
            continue;
        }
    }
}

// Where a hand is now (degrees round the car) and how far it is lifted off the rim (0 .. 1)
static float HandAt(const Hand& h, float turn, float& lift)
{
    if (h.holding)
        return lift = 0, h.on + turn;
    const float s = std::clamp(h.t / std::max(h.take, 0.01f), 0.0f, 1.0f), e = s * s * s * (10 + s * (6 * s - 15)); // (at rest at both ends, and no jolt there)
    lift = std::sin(kPi * e);
    return h.from + (h.to + turn - h.from) * e;
}

// The two-bone reach: the elbow for a shoulder, a wrist and a way the elbow points (lengths a, b)
static V3 Elbow(V3 s, V3 w, V3 pole, float a, float b)
{
    const V3 d = w - s;
    const float l = std::clamp(std::sqrt(Dot(d, d)), std::fabs(a - b) + 0.01f, a + b - 0.002f);
    const V3 dir = Unit(d);
    const float along = (a * a - b * b + l * l) / (2 * l), up = std::sqrt(std::max(a * a - along * along, 0.0f));
    V3 q = pole - s;
    q = Unit(q - dir * Dot(q, dir));
    return s + dir * along + q * up;
}

// GT4's own driver's arm on this arm's bones: his skin bent from how he sat (Driver::Side) to here, into g_figure
struct Pose { V3 grip, x, y, z, wrist, elbow, shoulder; }; // x, y, z: the hand's ways (thumb along the rim, out, to the driver)
static float Step(float a, float b, float v)
{
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
static Pose Taken(const cabin::Driver::Side& s)
{
    const auto v = [&](int k) { return V3{ s.at[k][0], s.at[k][1], s.at[k][2] }; };
    return { v(0), v(1), v(2), v(3), v(4), v(5), v(6) };
}
struct Bone { V3 o, x, y, z; float length; };
struct Bones { Bone hand, fore, upper; float roll; };
static Bones BonesOf(const Pose& p)
{
    Bones b;
    const V3 f = p.wrist - p.elbow, u = p.shoulder - p.elbow, fy = Unit(f), uy = Unit(u), hinge = Unit(Cross(u, f));
    b.hand = { p.grip, p.x, p.y, p.z, 1 };
    b.fore = { p.elbow, hinge, fy, Cross(hinge, fy), std::sqrt(Dot(f, f)) };
    b.upper = { p.elbow, hinge, uy, Cross(hinge, uy), std::sqrt(Dot(u, u)) };
    b.roll = std::atan2(Dot(p.y, b.fore.z), Dot(p.y, b.fore.x)); // (how the hand lies on the forearm, round it)
    return b;
}
static void SkinArm(std::vector<dash::Part>& out, const cabin::Driver& d, int side, const Pose& now, float light)
{
    const Pose was = Taken(d.side[side]);
    const Bones a = BonesOf(was), b = BonesOf(now);
    const float roll = std::remainder(b.roll - a.roll, 2 * kPi);
    const V3 up = Unit(was.elbow - was.wrist), fold = Unit(Unit(was.wrist - was.elbow) - Unit(was.shoulder - was.elbow));
    const auto move = [](const Bone& f, const Bone& t, V3 v, bool way, float turn) {
        const V3 r = way ? v : v - f.o;
        float x = Dot(r, f.x), y = Dot(r, f.y) * (way ? 1.0f : t.length / f.length), z = Dot(r, f.z);
        if (turn != 0)
        {
            const float c = std::cos(turn), s = std::sin(turn), q = x * c - z * s;
            z = x * s + z * c, x = q;
        }
        const V3 w = t.x * x + t.y * y + t.z * z;
        return way ? w : t.o + w;
    };
    const char* const name = side ? "right:" : "left:";
    for (const ownwheel::Piece& p : d.model.pieces)
    {
        if (p.material.rfind(name, 0) != 0 || g_figure.size() + p.vertices.size() * 40 + p.indices.size() * 2 + 32 > (4u << 20))
            continue;
        dash::Part q;
        q.mesh = dash::kFigureAt + uint32_t(g_figure.size()), q.verts = uint32_t(p.vertices.size()), q.indices = uint32_t(p.indices.size());
        size_t at = g_figure.size();
        g_figure.resize(at + p.vertices.size() * 40);
        for (const ownwheel::Vertex& v : p.vertices)
        {
            const V3 v0{ v.p[0], v.p[1], v.p[2] }, n0{ v.n[0], v.n[1], v.n[2] };
            const float hand = 1 - Step(-0.015f, 0.05f, Dot(v0 - was.wrist, up)), upper = (1 - hand) * (1 - Step(-0.05f, 0.05f, Dot(v0 - was.elbow, fold))), fore = 1 - hand - upper;
            const float turn = roll * Step(0.05f, 0.95f, Dot(v0 - a.fore.o, a.fore.y) / a.fore.length); // (the wrist's roll, spread along the forearm)
            V3 pos, n;
            if (hand > 0)
                pos = pos + move(a.hand, b.hand, v0, false, 0) * hand, n = n + move(a.hand, b.hand, n0, true, 0) * hand;
            if (fore > 0)
                pos = pos + move(a.fore, b.fore, v0, false, turn) * fore, n = n + move(a.fore, b.fore, n0, true, turn) * fore;
            if (upper > 0)
                pos = pos + move(a.upper, b.upper, v0, false, 0) * upper, n = n + move(a.upper, b.upper, n0, true, 0) * upper;
            // (his sleeve ends open at the shoulder: drawn on, back and down to where a body would be, out of sight)
            if (const float end = upper * Step(0.55f, 1.0f, Dot(v0 - a.upper.o, a.upper.y) / a.upper.length); end > 0)
                pos = pos + V3{ side ? -0.04f : 0.04f, -0.14f, 0.34f } * end;
            n = Unit(n);
            const float w[10] = { pos.x, pos.y, pos.z, v.uv[0], v.uv[1], 1, n.x, n.y, n.z, 0 };
            std::memcpy(g_figure.data() + at, w, 40), at += 40;
        }
        g_figure.resize((g_figure.size() + 15) & ~size_t(15));
        q.index = dash::kFigureAt + uint32_t(g_figure.size());
        const uint8_t* ix = reinterpret_cast<const uint8_t*>(p.indices.data());
        g_figure.insert(g_figure.end(), ix, ix + p.indices.size() * 2);
        g_figure.resize((g_figure.size() + 15) & ~size_t(15));
        q.at[0][0] = q.at[1][1] = q.at[2][2] = 1;
        q.figure = q.cabin = true, q.picture = p.picture >= 0 ? kDriverPictures + p.picture : -1, q.repeat = p.repeat;
        for (int c = 0; c < 3; c++)
            q.dark[c] = 18 * light, q.key[c] = 82 * light, q.fill[c] = 35 * light, q.shine[c] = 4 * light;
        out.push_back(q);
    }
}
// The hand on the rim, rolled round it and turned a little on it from how GT4's driver holds his, to where its forearm comes
// from (f: his forearm's way from the wrist, d: this one's, both in the hand's ways as he had them)
static void TurnHand(V3 (&w)[3], V3 f, V3 d)
{
    const float roll = std::clamp(std::remainder(std::atan2(d.z, d.y) - std::atan2(f.z, f.y), 2 * kPi), -1.2f, 1.2f), c = std::cos(roll), s = std::sin(roll);
    const V3 x = w[0], y = w[1] * c + w[2] * s, z = w[2] * c - w[1] * s;
    const float l = std::sqrt(f.y * f.y + f.z * f.z), m = std::sqrt(d.y * d.y + d.z * d.z);
    const V3 q = y * (f.y / l) + z * (f.z / l);
    const float yaw = std::clamp(std::atan2(d.x, m) - std::atan2(f.x, l), -0.6f, 0.6f), e = std::cos(yaw), g = std::sin(yaw);
    const V3 from[3] = { x, y, z };
    for (int k = 0; k < 3; k++)
    {
        const float a = Dot(from[k], q), b = Dot(from[k], x);
        w[k] = from[k] - q * a - x * b + (q * e + x * g) * a + (x * e - q * g) * b;
    }
}

// The arms' parts: the wheel's middle, its axes unturned (x right, u up along it, n towards the driver), its turn (radians, +
// left), the rim's radius (its middle line), the eye
static void ArmParts(std::vector<dash::Part>& out, V3 c, V3 x, V3 u, V3 n, float turnRad, float rim, V3 eye, const cabin::Cabin::ArmsAt& set, float light)
{
    const cabin::Driver* driver = g_cabin->driver.get(); // (none: plain arms of our own)
    if (g_arms.car != g_cabin.get())
        g_arms = {}, g_arms.car = g_cabin.get();
    static LARGE_INTEGER last{};
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    const float dt = last.QuadPart ? std::min(float(double(t.QuadPart - last.QuadPart) / double(f.QuadPart)), 0.1f) : 0.0f;
    last = t;
    const float turn = turnRad * 180 / kPi;
    StepHands(turn, dt);

    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const auto lit = [&](dash::Part& p, const float* rgb) {
        for (int k = 0; k < 3; k++)
            p.dark[k] = 30 * b * rgb[k], p.key[k] = 150 * b * rgb[k], p.fill[k] = 62 * b * rgb[k], p.shine[k] = 6 * b;
        p.figure = true, p.cabin = true; // (its depth among the cabin's)
    };
    const float suit[3] = { set.suit[0], set.suit[1], set.suit[2] }, glove[3] = { 0.46f, 0.46f, 0.47f };
    const auto put = [&](int mesh, V3 ax, V3 ay, V3 az, V3 at, const float* rgb) {
        dash::Part p;
        const Range& g = g_range[mesh];
        p.mesh = g.mesh, p.index = g.index, p.verts = g.verts, p.indices = g.indices;
        const float rows[3][4] = { { ax.x, ay.x, az.x, at.x }, { ax.y, ay.y, az.y, at.y }, { ax.z, ay.z, az.z, at.z } };
        std::memcpy(p.at, rows, sizeof rows);
        lit(p, rgb);
        out.push_back(p);
    };
    // How he sits: from car to car the wheel is 23 to 83 cm before the eyes, so the shoulders go along the seat until the arms
    // are bent as a driver's are with the hands at rest (within 17 cm forward, 12 back), then the arms are a little longer
    const auto seat = [&](float side) { return eye + V3{ side * 0.185f, -0.255f, 0.09f }; };
    const auto rest = [&](float back) {
        float most = 0;
        for (const float side : { -1.0f, 1.0f })
        {
            const float a = -side * 80 * kPi / 180;
            const V3 d = c + u * (std::cos(a) * rim) - x * (std::sin(a) * rim) - seat(side) - V3{ 0, 0, back };
            most = std::max(most, std::sqrt(Dot(d, d)));
        }
        return most;
    };
    const float kNear = 0.44f, kFar = driver ? 0.58f : 0.54f, kLean = 0.10f; // (kLean: how much further forward a shoulder goes to reach)
    float back = 0;
    while (rest(back) > kFar && back > -0.17f)
        back -= 0.005f;
    while (rest(back) < kNear && back < 0.12f)
        back += 0.005f;
    const float scale = set.scale * std::clamp(rest(back) / kFar, 1.0f, 1.10f), upperLen = (driver ? 0.292f : 0.295f) * scale, foreLen = (driver ? 0.314f : 0.262f) * scale;
    for (int k = 0; k < 2; k++)
    {
        const float side = k == 0 ? -1.0f : 1.0f; // (left, right)
        float lift;
        const float at = HandAt(g_arms.h[k], turn, lift) * kPi / 180;
        // the rim here: out from the middle, along it (the way + goes), the hand's own ways
        const V3 o = u * std::cos(at) - x * std::sin(at), tangent = u * -std::sin(at) - x * std::cos(at);
        const float way = std::fmod(at * 180 / kPi - turn + 3600.0f, 360.0f) / 5; // (the rim there: not round in every car)
        const int w0 = int(way) % 72;
        const float here = g_cabin->rimBy[w0] + (g_cabin->rimBy[(w0 + 1) % 72] - g_cabin->rimBy[w0]) * (way - std::floor(way));
        const V3 grip = c + o * (here * (1 - 0.10f * lift)) + n * (0.055f * lift);
        // the shoulder: beside and under the eyes, a little behind them
        const V3 sits = seat(side) + V3{ side * set.shift[0], set.shift[1], back + set.shift[2] };
        V3 shoulder = sits;
        // the wrist and the elbow, each from the other: the hand rolls round the rim, and turns a little on it, to where its arm is
        V3 hx = tangent * -1, hy = o, hz = n, wrist, elbow;
        const V3 thumb = hx;
        if (driver)
        {
            const Pose was = Taken(driver->side[k]);
            const auto ways = [&](V3 v) { return V3{ Dot(v, was.x), Dot(v, was.y), Dot(v, was.z) }; };
            const V3 w = ways(was.wrist - was.grip), f = ways(Unit(was.elbow - was.wrist));
            V3 h[3] = { thumb, o, n };
            for (int pass = 0; pass < 6; pass++)
            {
                wrist = grip + h[0] * w.x + h[1] * w.y + h[2] * w.z;
                const V3 d = wrist - sits;
                shoulder = sits + Unit(d) * std::clamp(std::sqrt(Dot(d, d)) - (upperLen + foreLen) * 0.985f, 0.0f, kLean);
                elbow = Elbow(shoulder, wrist, shoulder + V3{ side * 0.22f, -0.45f, 0.05f }, upperLen, foreLen);
                const V3 e = Unit(elbow - wrist);
                h[0] = thumb, h[1] = o, h[2] = n;
                TurnHand(h, f, { Dot(e, thumb), Dot(e, o), Dot(e, n) });
            }
            wrist = grip + h[0] * w.x + h[1] * w.y + h[2] * w.z;
            SkinArm(out, *driver, k, { grip, h[0], h[1], h[2], wrist, elbow, shoulder }, b);
            continue;
        }
        V3 to = Unit(shoulder + V3{ side * 0.10f, -0.26f, 0 } - grip);
        for (int pass = 0; pass < 4; pass++)
        {
            const float roll = std::clamp(std::atan2(Dot(to, o), Dot(to, n)), -1.15f, 0.85f);
            const V3 back = n * std::cos(roll) + o * std::sin(roll);
            const float yaw = std::clamp(std::atan2(Dot(to, thumb), std::max(Dot(to, back), 0.05f)), -0.45f, 0.45f);
            hz = back * std::cos(yaw) + thumb * std::sin(yaw), hx = thumb * std::cos(yaw) - back * std::sin(yaw), hy = Cross(hz, hx);
            wrist = grip + hz * kPalm + hy * 0.010f;
            const V3 d = wrist - sits; // (forward as far as it must to reach, as a body leans)
            const float l = std::sqrt(Dot(d, d)), most = (upperLen + foreLen) * 0.985f;
            shoulder = sits + Unit(d) * std::clamp(l - most, 0.0f, kLean);
            elbow = Elbow(shoulder, wrist, shoulder + V3{ side * 0.22f, -0.45f, 0.05f }, upperLen, foreLen);
            to = Unit(elbow - grip);
        }
        // the sleeves: y along the bone, x and z across it
        const auto bone = [&](int mesh, V3 from, V3 to, const float* rgb) {
            const V3 along = to - from, ay = Unit(along), ax = Unit(hx - ay * Dot(hx, ay)), az = Cross(ax, ay);
            put(mesh, ax, along, az, from, rgb);
        };
        bone(kUpper, shoulder, elbow, suit);
        bone(kFore, elbow, wrist, suit);
        const auto ball = [&](V3 at2, float r, const float* rgb) { put(kBall, { r, 0, 0 }, { 0, r, 0 }, { 0, 0, r }, at2, rgb); };
        ball(shoulder, 0.055f, suit), ball(elbow, 0.0455f, suit);
        const V3 cy = Unit(wrist - elbow), cx = Unit(hx - cy * Dot(hx, cy));
        put(kCuff, cx, cy, Cross(cx, cy), wrist, glove);
        put(k == 0 ? kGloveL : kGloveR, hx, hy, hz, grip, glove);
    }
}
