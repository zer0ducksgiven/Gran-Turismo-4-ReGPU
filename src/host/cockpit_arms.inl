// The driver's arms and legs in a closed car (included by cockpit_dash.cpp): GT4 draws only a flat black figure there, so these are
// ours. Sleeves and gloves made here once; each picture the shoulders stand where the car's eye says the driver sits, each hand
// holds the rim, and a two-bone reach (shoulder, elbow, wrist) bends the arm to it. The hands keep hold as the wheel turns, and
// past each one's comfortable reach it lets go and takes the rim again further round, one hand at a time (hand over hand), so a
// wheel turned 900 degrees is followed all the way; near the middle they come back to a quarter to three. A cabin's ini may
// move the shoulders (arms = <wider> <higher> <further back> [<arm length scale>]) or leave the arms out (arms = off).
// The motion is ours, made from first principles and from watching drivers; the arms are GT4's own driver's (the folder driver:
// taken from the player's disc), or plain ones of ours where that is missing.

// --- the meshes
struct Ring { V3 p, side; float w, h; }; // a section: its middle, which way it is wide, half its width and half its height
// a skin over sections, closed and rounded at both ends; its normals from its own triangles. inner: the triangles on the inside of
// a hand (the way Cross(along, side) goes) are put there, to have a colour of their own
static void Skin(Mesh& m, const std::vector<Ring>& line, int around = 16, bool rounded = true, std::vector<uint16_t>* inner = nullptr, float from2 = 0.35f)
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
    const auto face = [&](int i, int j, int k, bool in) {
        Vertex &a = m.v[size_t(i)], &b = m.v[size_t(j)], &c = m.v[size_t(k)];
        const V3 f = Cross(b.p - a.p, c.p - a.p);
        a.n = a.n + f, b.n = b.n + f, c.n = c.n + f;
        for (const int q : { i, j, k })
            (in ? *inner : m.i).push_back(uint16_t(q));
    };
    for (int k = 0; k + 1 < rings; k++)
        for (int c = 0; c < around; c++)
        {
            const int q0 = from + k * around + c, q1 = from + k * around + (c + 1) % around, q2 = q0 + around, q3 = q1 + around;
            const bool in = inner && std::sin(2 * kPi * (float(c) + 0.5f) / float(around)) > from2;
            face(q0, q1, q2, in), face(q1, q3, q2, in);
        }
    for (size_t k = size_t(from); k < m.v.size(); k++)
        m.v[k].n = Unit(m.v[k].n);
}
// A sleeve or a trouser leg along y, 0 to `length` (metres; stretched a little to the bone's), with a few folds of its cloth;
// calf: how much thicker it is a third of the way along
static Mesh Sleeve(float length, float r0, float r1, float folds, float calf = 0)
{
    Mesh m;
    std::vector<Ring> line;
    constexpr int kSteps = 30;
    for (int s = 0; s <= kSteps; s++)
    {
        const float t = float(s) / kSteps, r = r0 + (r1 - r0) * t + calf * std::sin(kPi * std::min(t * 1.5f, 1.0f));
        const float fold = folds * (std::sin(t * 31) * 0.6f + std::sin(t * 53 + 1.7f) * 0.4f) * (0.35f + std::fabs(2 * t - 1));
        line.push_back({ { 0, t * length, 0 }, { 1, 0, 0 }, r + fold, (r + fold) * 0.92f });
    }
    Skin(m, line, 20, false);
    return m;
}
// A left hand about something round and long (the wheel's rim, a gear knob) whose middle is at 0 and which lies along x: the thumb's end
// is +x, z goes to the wrist, y out of the back of the hand. As a racing driver holds a wheel at a quarter to three: the palm's
// edge and the roots of the fingers on the rim's outside, the fingers round behind it, each bone laid against it, their tips
// just showing on its inside, and the thumb hooked over its near face, where the spoke is. closed 0: about to take hold.
constexpr float kPalm = 0.094f, kRimHalf = 0.0155f; // from the rim's middle to the wrist; half the rim's thickness
struct HandShape { Mesh m; std::vector<uint16_t> inner; }; // inner: the palm's and the fingers' insides (m's points)
static HandShape MakeHand(float round, float closed)
{
    HandShape h;
    const V3 X{ 1, 0, 0 };
    struct Ball { V3 p; float r; int of; };
    std::vector<Ball> balls; // (what shades what: Shade below)
    std::vector<int> part;   // whose each point is
    const auto skin = [&](const std::vector<Ring>& line, int around, float from2 = 0.35f, bool rounded = true) {
        const int me = balls.empty() ? 0 : balls.back().of + 1;
        Skin(h.m, line, around, rounded, &h.inner, from2);
        for (size_t k = 0; k < line.size(); k += line.size() > 10 ? 2 : 1)
            if (line[k].w > line[k].h * 1.6f) // (a flat one: two beside each other)
                for (const float e : { -0.55f, 0.55f })
                    balls.push_back({ line[k].p + line[k].side * (e * line[k].w), line[k].h, me });
            else
                balls.push_back({ line[k].p, line[k].h, me });
        part.resize(h.m.v.size(), me);
    };
    const float in = round - kRimHalf; // (a thicker thing: everything further from its middle)
    const bool knob = in > 0;
    // the hand, from inside its cuff to its knuckles
    skin({ { { 0.000f, 0.012f + in, 0.098f }, X, 0.0255f, 0.0185f }, { { 0.000f, 0.014f + in, 0.080f }, X, 0.0320f, 0.0190f },
           { { 0.000f, 0.0185f + in, 0.056f }, X, 0.0385f, 0.0175f }, { { 0.000f, 0.0235f + in, 0.032f }, X, 0.0410f, 0.0155f }, { { 0.000f, 0.0270f + in, 0.013f }, X, 0.0405f, 0.0135f },
           { { 0.000f, 0.0275f + in, 0.002f }, X, 0.0385f, 0.0120f } }, 24, 0.55f);
    // the edge of the palm, below the little finger, and the ball of the thumb
    skin({ { { -0.024f, 0.008f + in, 0.078f }, X, 0.0120f, 0.0130f }, { { -0.029f, 0.011f + in, 0.055f }, X, 0.0125f, 0.0140f }, { { -0.030f, 0.017f + in, 0.034f }, X, 0.0110f, 0.0120f } }, 14, -0.2f);
    skin({ { { 0.012f, 0.008f + in, 0.086f }, X, 0.0130f, 0.0125f }, { { 0.025f, 0.003f + in, 0.066f }, X, 0.0160f, 0.0155f }, { { 0.036f, -0.001f + in, 0.046f }, X, 0.0145f, 0.0140f },
           { { 0.042f, -0.004f + in, 0.034f }, X, 0.0120f, 0.0120f } }, 16, 2.0f); // (light all round: it is what the driver sees)
    // the web between the thumb and the first finger
    skin({ { { 0.036f, 0.000f + in, 0.040f }, X, 0.0110f, 0.0110f }, { { 0.036f, 0.010f + in, 0.026f }, X, 0.0095f, 0.0095f }, { { 0.031f, 0.021f + in, 0.012f }, X, 0.0095f, 0.0095f } }, 12, 2.0f);
    // the fingers, the little one first: from the knuckle, each bone turned until it lies on what is held
    static const float at[4][3] = { { -0.0305f, 0.0235f, 0.0060f }, { -0.0105f, 0.0270f, -0.0010f }, { 0.0105f, 0.0285f, -0.0030f }, { 0.0310f, 0.0270f, 0.0000f } };
    static const float bone[4][3] = { { 0.034f, 0.021f, 0.018f }, { 0.043f, 0.027f, 0.021f }, { 0.046f, 0.030f, 0.021f }, { 0.043f, 0.026f, 0.020f } };
    static const float thick[4] = { 0.0088f, 0.0099f, 0.0104f, 0.0102f }, loose[3] = { 14, 24, 14 }, most[3] = { 88, 105, 70 };
    for (int f = 0; f < 4; f++)
    {
        V3 joint[4] = { { at[f][0], at[f][1] + in, at[f][2] } };
        float turned = 0;
        for (int b = 0; b < 3; b++)
        {
            const float y = joint[b].y, z = joint[b].z, d = std::sqrt(y * y + z * z), r = round + thick[f] * (0.93f - 0.07f * float(b));
            float on = std::atan2(y, z) * 180 / kPi; // the way to the middle, and from it the way that only just touches
            while (on < turned - 90)
                on += 360;
            on -= std::asin(std::min(r / std::max(d, 1e-4f), 1.0f)) * 180 / kPi;
            const float bend = loose[b] + (std::clamp(on - turned, 0.0f, most[b]) - loose[b]) * closed;
            turned += bend;
            const float a = turned * kPi / 180, l = bone[f][b];
            joint[b + 1] = joint[b] + V3{ -at[f][0] * (knob ? 0.24f : 0.10f) * l / 0.043f, -std::sin(a) * l, -std::cos(a) * l };
        }
        // its middle line, the joints rounded, a little thicker at each
        std::vector<Ring> line{ { joint[0] + V3{ 0, -0.002f, 0.016f }, X, thick[f] * 0.95f, thick[f] * 0.95f } };
        const float wide[4] = { 1.05f, 1.02f, 0.93f, 0.84f };
        for (int b = 0; b < 4; b++)
            line.push_back({ joint[b] + (b == 3 ? Unit(joint[2] - joint[3]) * (thick[f] * 0.8f) : V3{}), X, thick[f] * wide[b], thick[f] * wide[b] });
        for (int cut = 0; cut < 2; cut++)
        {
            std::vector<Ring> next{ line.front() };
            for (size_t k = 0; k + 1 < line.size(); k++)
                for (const float t : { 0.25f, 0.75f })
                    next.push_back({ line[k].p + (line[k + 1].p - line[k].p) * t, X, line[k].w + (line[k + 1].w - line[k].w) * t, line[k].h + (line[k + 1].h - line[k].h) * t });
            next.push_back(line.back());
            line = std::move(next);
        }
        skin(line, 14, -0.35f); // (their tips, which are all the driver sees of them, dark)
    }
    // the thumb: over the near face and hooked round the inside; open, along it
    {
        const V3 shut[4] = { { 0.040f, -0.003f + in, 0.038f }, { 0.050f, -0.0145f, 0.0330f + in }, { 0.0590f, -0.0245f - in, 0.0170f }, { 0.0640f, -0.0265f - in, -0.0030f } };
        const V3 ball[4] = { { 0.039f, -0.003f + in, 0.040f }, { 0.041f, -0.0120f, 0.0260f }, { 0.0365f, -0.0190f, 0.0060f }, { 0.0300f, -0.0230f, -0.0130f } }; // (down a knob's side)
        const V3 wide[4] = { { 0.040f, -0.002f + in, 0.038f }, { 0.056f, -0.0080f, 0.0360f + in }, { 0.0740f, -0.0130f - in, 0.0270f }, { 0.0880f, -0.0150f - in, 0.0130f } };
        std::vector<Ring> line;
        const float thickness[4] = { 0.0125f, 0.0122f, 0.0112f, 0.0092f };
        for (int k = 0; k < 4; k++)
            line.push_back({ wide[k] + ((knob ? ball : shut)[k] - wide[k]) * closed, X, thickness[k], thickness[k] * 0.94f });
        for (int cut = 0; cut < 2; cut++)
        {
            std::vector<Ring> next{ line.front() };
            for (size_t k = 0; k + 1 < line.size(); k++)
                for (const float t : { 0.25f, 0.75f })
                    next.push_back({ line[k].p + (line[k + 1].p - line[k].p) * t, X, line[k].w + (line[k + 1].w - line[k].w) * t, line[k].h + (line[k + 1].h - line[k].h) * t });
            next.push_back(line.back());
            line = std::move(next);
        }
        for (size_t k = 0; k < line.size(); k++) // (its pad towards what it holds)
        {
            const V3 along = Unit(line[std::min(k + 1, line.size() - 1)].p - line[k ? k - 1 : 0].p), pad = Unit(V3{ 0, -line[k].p.y, -line[k].p.z } - V3{ 0.01f, 0, 0 });
            line[k].side = Unit(Cross(pad, along));
        }
        skin(line, 14, 0.30f);
    }
    // soft shadows, as a cabin's points have theirs (cockpit_shade.cpp): the normal shorter the more of the hand is before it
    for (size_t k = 0; k < h.m.v.size(); k++)
    {
        Vertex& v = h.m.v[k];
        float shut = 0;
        for (const Ball& b : balls)
        {
            if (b.of == part[k])
                continue;
            const V3 d = b.p - v.p;
            const float l2 = std::max(Dot(d, d), b.r * b.r * 0.8f), facing = Dot(d, v.n) / std::sqrt(l2);
            shut += std::max(facing + 0.15f, 0.0f) * b.r * b.r / l2 * 0.42f;
        }
        v.n = v.n * std::clamp(1.0f - shut, 0.30f, 1.0f);
    }
    return h;
}
static HandShape Mirrored(HandShape h)
{
    for (Vertex& v : h.m.v)
        v.p.x = -v.p.x, v.n.x = -v.n.x;
    for (auto* i : { &h.m.i, &h.inner })
        for (size_t k = 0; k + 2 < i->size(); k += 3)
            std::swap((*i)[k + 1], (*i)[k + 2]);
    return h;
}
// closing, in five steps, on the rim and on a gear knob (g_grips[knob][step], left hands); between two steps the points go straight
constexpr int kGripSteps = 5;
constexpr float kKnobHalf = 0.0210f;
static std::vector<HandShape> g_grips[2];

// A racing boot, its heel's bottom end at 0, the toe at -z, 28 cm long; inner: its sole
constexpr float kBall = 0.190f; // from the heel to the ball of the foot
constexpr V3 kAnkle{ 0, 0.088f, -0.052f };
static HandShape Boot()
{
    HandShape b;
    const V3 X{ 1, 0, 0 };
    static const float at[][5] = { // z, x, y, half its width, half its height
        { -0.004f, 0, 0.030f, 0.024f, 0.030f }, { -0.018f, 0, 0.040f, 0.032f, 0.042f }, { -0.045f, 0, 0.050f, 0.0350f, 0.053f }, { -0.080f, 0, 0.047f, 0.0350f, 0.050f }, { -0.115f, 0.001f, 0.037f, 0.0375f, 0.040f },
        { -0.150f, 0.002f, 0.029f, 0.0430f, 0.032f }, { -0.185f, 0.003f, 0.023f, 0.0470f, 0.027f }, { -0.220f, 0.003f, 0.019f, 0.0460f, 0.023f }, { -0.250f, 0.002f, 0.016f, 0.0390f, 0.019f }, { -0.268f, 0.001f, 0.014f, 0.0290f, 0.015f } };
    std::vector<Ring> line;
    for (const auto& q : at)
        line.push_back({ { q[1], q[2] + 0.004f, q[0] }, X, q[3], q[4] });
    Skin(b.m, line, 24, true, &b.inner, 0.72f);
    for (Vertex& v : b.m.v) // (flat underneath)
        if (v.p.y < 0)
            v.p.y = 0;
    return b;
}

static void MakeArmMeshes()
{
    Mesh ball, cuff, strap, shaft;
    Skin(ball, { { { 0, -0.02f, 0 }, { 1, 0, 0 }, 1, 1 }, { { 0, 0.02f, 0 }, { 1, 0, 0 }, 1, 1 } }, 20);
    // the glove's gauntlet, over the sleeve's end: along y, metres; its edge is rolled
    Skin(cuff, { { { 0, -0.082f, 0 }, { 1, 0, 0 }, 0.0385f, 0.0350f }, { { 0, -0.085f, 0 }, { 1, 0, 0 }, 0.0420f, 0.0385f }, { { 0, -0.082f, 0 }, { 1, 0, 0 }, 0.0432f, 0.0395f }, { { 0, -0.070f, 0 }, { 1, 0, 0 }, 0.0418f, 0.0380f },
                 { { 0, -0.040f, 0 }, { 1, 0, 0 }, 0.0365f, 0.0320f }, { { 0, -0.016f, 0 }, { 1, 0, 0 }, 0.0315f, 0.0258f }, { { 0, 0.004f, 0 }, { 1, 0, 0 }, 0.0300f, 0.0236f }, { { 0, 0.014f, 0 }, { 1, 0, 0 }, 0.0270f, 0.0200f } }, 24, false);
    // the strap round the wrist
    Skin(strap, { { { 0, -0.030f, 0 }, { 1, 0, 0 }, 0.0330f, 0.0275f }, { { 0, -0.029f, 0 }, { 1, 0, 0 }, 0.0356f, 0.0305f }, { { 0, -0.010f, 0 }, { 1, 0, 0 }, 0.0326f, 0.0264f }, { { 0, -0.009f, 0 }, { 1, 0, 0 }, 0.0300f, 0.0240f } }, 24, false);
    // a boot's shaft, up the shin from the ankle
    Skin(shaft, { { { 0, -0.030f, 0 }, { 1, 0, 0 }, 0.0330f, 0.0380f }, { { 0, 0.000f, 0 }, { 1, 0, 0 }, 0.0370f, 0.0440f }, { { 0, 0.050f, 0 }, { 1, 0, 0 }, 0.0410f, 0.0460f }, { { 0, 0.105f, 0 }, { 1, 0, 0 }, 0.0500f, 0.0520f },
                  { { 0, 0.112f, 0 }, { 1, 0, 0 }, 0.0520f, 0.0540f }, { { 0, 0.108f, 0 }, { 1, 0, 0 }, 0.0450f, 0.0470f } }, 22, false);
    Keep(kUpper, Sleeve(kUpperLong, 0.054f, 0.045f, 0.0012f)), Keep(kFore, Sleeve(kForeLong, 0.045f, 0.027f, 0.0012f)), Keep(kBallMesh, ball), Keep(kCuff, cuff), Keep(kStrap, strap);
    Keep(kThigh, Sleeve(kThighLong, 0.086f, 0.064f, 0.0020f)), Keep(kShin, Sleeve(kShinLong, 0.0630f, 0.043f, 0.0018f, 0.006f)), Keep(kShaft, shaft);
    for (int n = 0; n < 2; n++)
        for (int k = 0; k < kGripSteps; k++)
            g_grips[n].push_back(MakeHand(n ? kKnobHalf : kRimHalf, float(k) / (kGripSteps - 1)));
    const auto both = [](int outer, HandShape h) {
        Keep(outer, h.m);
        h.m.i = h.inner;
        Keep(outer + 1, h.m);
    };
    both(kGloveL, g_grips[0].back()), both(kGloveR, Mirrored(g_grips[0].back())), both(kBoot, Boot());
}

// --- the hands on the rim. Angles round the wheel (degrees) as the driver sees it: 0 at the top, + to the left; turn + left.
struct Hand
{
    float on = 0;        // holding: where on the wheel (the wheel's own angle), so where it is now is on + turn
    bool holding = true;
    float from = 0, to = 0, t = 0, take = 0; // moving: from this place (as it is round the car) to `to` on the wheel, t of take seconds
    float home = 0, lo = 0, hi = 0;          // where it rests, and how far round it reaches while holding
};
static float g_step = 0; // seconds since the last picture
struct Arms
{
    Hand h[2]; // left, right
    float turn = 0;
    bool set = false;
    ULONGLONG still = 0; // when a hand last took hold anew
    const void* car = nullptr;
} g_arms;

constexpr float kHome = 90; // a quarter to three, as racing drivers are taught: each hand can turn the wheel half way round without letting go

// Step the hands to the wheel's turn now (degrees), dt seconds on. away: the one at the gear lever (-1: neither); it comes back to where it rests
static void StepHands(float turn, float dt, int away)
{
    Arms& A = g_arms;
    if (!A.set)
    {
        A.h[0] = { 90, true, 0, 0, 0, 0, kHome, -35, 142 };
        A.h[1] = { -90, true, 0, 0, 0, 0, -kHome, -142, 35 };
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
        if (k == away)
        {
            h.holding = true, h.on = h.home - turn, A.still = now;
            continue;
        }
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
            if (o.holding && 1 - k != away && std::fabs(target - limit) > 30)
            {
                h.holding = false, h.from = at, h.to = target - turn, h.t = 0, h.take = 0.24f + std::fabs(target - at) / 700.0f;
                continue;
            }
            h.on = limit - turn; // (no room yet: it slides on the rim)
            continue;
        }
        // near the middle and still, the hands go back to where they rest, one at a time
        if (std::fabs(turn) < 25 && std::fabs(moved) < 0.6f && o.holding && 1 - k != away && now - A.still > 350 && std::fabs(at - h.home) > 28 && (k == 0 || std::fabs(o.on + turn - o.home) <= 28))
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

// How a hand is held: where what it holds has its middle, the hand's own ways (MakeHand), how far it is closed (0..1) and on what
struct Held { V3 at, x, y, z; float closed = 1; int on = 0; };
static Held Between(const Held& a, const Held& b, float t)
{
    Held h;
    h.at = a.at + (b.at - a.at) * t;
    h.z = Unit(a.z + (b.z - a.z) * t);
    const V3 y = a.y + (b.y - a.y) * t;
    h.y = Unit(y - h.z * Dot(y, h.z)), h.x = Cross(h.y, h.z);
    return h;
}
// A hand part of the way closed, into g_figure: between two of g_grips' steps
static void HandNow(std::vector<dash::Part>& out, const dash::Part (&like)[2], const Held& h, bool right)
{
    const float s = std::clamp(h.closed, 0.0f, 1.0f) * (kGripSteps - 1);
    const int k = std::min(int(s), kGripSteps - 2);
    const float t = s - float(k);
    const HandShape &a = g_grips[h.on][size_t(k)], &b = g_grips[h.on][size_t(k + 1)];
    if (g_figure.size() + a.m.v.size() * 40 + (a.m.i.size() + a.inner.size()) * 2 + 64 > (4u << 20))
        return;
    const uint32_t mesh = dash::kFigureAt + uint32_t(g_figure.size());
    size_t at = g_figure.size();
    g_figure.resize(at + a.m.v.size() * 40);
    const float side = right ? -1.0f : 1.0f;
    for (size_t i = 0; i < a.m.v.size(); i++, at += 40)
    {
        const V3 p = a.m.v[i].p + (b.m.v[i].p - a.m.v[i].p) * t, n = a.m.v[i].n + (b.m.v[i].n - a.m.v[i].n) * t;
        const float w[10] = { p.x * side, p.y, p.z, 0, 0, 1, n.x * side, n.y, n.z, 0 };
        std::memcpy(g_figure.data() + at, w, 40);
    }
    g_figure.resize((g_figure.size() + 15) & ~size_t(15));
    for (int c = 0; c < 2; c++)
    {
        const std::vector<uint16_t>& order = c ? a.inner : a.m.i;
        dash::Part q = like[c];
        q.mesh = mesh, q.verts = uint32_t(a.m.v.size()), q.index = dash::kFigureAt + uint32_t(g_figure.size()), q.indices = uint32_t(order.size());
        const size_t from = g_figure.size();
        g_figure.resize((from + order.size() * 2 + 15) & ~size_t(15));
        for (size_t i = 0; i + 2 < order.size(); i += 3)
        {
            const uint16_t tri[3] = { order[i], order[i + (right ? 2 : 1)], order[i + (right ? 1 : 2)] };
            std::memcpy(g_figure.data() + from + i * 2, tri, 6);
        }
        out.push_back(q);
    }
}
// What he wears: a race suit, light gloves dark inside, boots of the same with a dark sole
constexpr float kGloveOut[3] = { 0.25f, 0.25f, 0.26f }, kGloveIn[3] = { 0.085f, 0.085f, 0.09f }, kTrim[3] = { 0.075f, 0.080f, 0.095f }, kBootOut[3] = { 0.12f, 0.12f, 0.13f }, kSoleIs[3] = { 0.035f, 0.035f, 0.037f };
using Stuff = cabin::Live;
static dash::Part Worn(int mesh, V3 ax, V3 ay, V3 az, V3 at, const float* rgb, uint8_t stuff, float gloss, float b)
{
    dash::Part p;
    const Range& g = g_range[mesh];
    p.mesh = g.mesh, p.index = g.index, p.verts = g.verts, p.indices = g.indices;
    const float rows[3][4] = { { ax.x, ay.x, az.x, at.x }, { ax.y, ay.y, az.y, at.y }, { ax.z, ay.z, az.z, at.z } };
    std::memcpy(p.at, rows, sizeof rows);
    for (int k = 0; k < 3; k++)
        p.dark[k] = 30 * b * rgb[k], p.key[k] = 150 * b * rgb[k], p.fill[k] = 62 * b * rgb[k], p.shine[k] = 5 * b * gloss;
    p.figure = true, p.cabin = true; // (its depth among the cabin's)
    p.stuff = stuff, p.gloss = gloss;
    return p;
}
// a sleeve along a bone: x across it as near `way` as can be
static dash::Part Along(int mesh, float length, V3 from, V3 to, V3 way, const float* rgb, uint8_t stuff, float gloss, float b)
{
    const V3 along = to - from, ay = Unit(along), ax = Unit(way - ay * Dot(way, ay));
    return Worn(mesh, ax, along * (1 / length), Cross(ax, ay), from, rgb, stuff, gloss, b);
}

// The arms' parts: the wheel's middle, its axes unturned (x right, u up along it, n towards the driver), its turn (radians, +
// left), the rim's radius (its middle line), the eye
static void ArmParts(std::vector<dash::Part>& out, V3 c, V3 x, V3 u, V3 n, float turnRad, float rim, V3 eye, const cabin::Cabin::ArmsAt& set, float light)
{
    const cabin::Driver* driver = g_cabin->driver.get(); // (none: plain arms of our own)
    const float turn = turnRad * 180 / kPi;
    // the hand nearer the lever goes to it
    const V3 foot{ g_cabin->leverAt.at[0], g_cabin->leverAt.at[1], g_cabin->leverAt.at[2] };
    const int shifts = g_shift.can ? (foot.x < c.x ? 0 : 1) : -1;
    const float gone = shifts >= 0 ? Smooth(g_shift.hand) : 0.0f;
    StepHands(turn, g_step, g_shift.hand > 0 ? shifts : -1);

    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const float suit[3] = { set.suit[0], set.suit[1], set.suit[2] };
    // How he sits: from car to car the wheel is 23 to 83 cm before the eyes, so the shoulders go along the seat until the arms
    // are bent as a driver's are with the hands at rest (within 17 cm forward, 12 back), then the arms are a little longer
    const auto seat = [&](float side) { return eye + V3{ side * 0.185f, -0.255f, 0.09f }; };
    const auto rest = [&](float back) {
        float most = 0;
        for (const float side : { -1.0f, 1.0f })
        {
            const float a = -side * kHome * kPi / 180;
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
    const float scale = set.scale * std::clamp(rest(back) / kFar, 1.0f, 1.10f), upperLen = (driver ? 0.292f : kUpperLong) * scale, foreLen = (driver ? 0.314f : kForeLong) * scale;
    for (int k = 0; k < 2; k++)
    {
        const float side = k == 0 ? -1.0f : 1.0f; // (left, right)
        const float away = k == shifts ? gone : 0.0f;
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
        V3 shoulder = sits, elbow, wrist;
        const V3 low{ side * 0.22f, -0.45f, 0.05f }; // (the elbows hang)
        const V3 thumb = tangent * -1;
        // from a wrist to the shoulder, which leans forward as far as it must to reach, and the elbow between
        const auto reach = [&](V3 to, float lean) {
            const V3 d = to - sits;
            wrist = to, shoulder = sits + Unit(d) * std::clamp(std::sqrt(Dot(d, d)) - (upperLen + foreLen) * 0.985f, 0.0f, lean);
            elbow = Elbow(shoulder, wrist, shoulder + low, upperLen, foreLen);
        };
        // the hand on the knob, from above: the palm over it, the fingers down its far side
        const auto onKnob = [&](float palm) {
            V3 lx, ly, lz;
            LeverWays(lx, ly, lz);
            const V3 knob = foot + lx * g_cabin->knob[0] + ly * g_cabin->knob[1] + lz * g_cabin->knob[2];
            Held h;
            h.on = 1;
            V3 to = Unit(sits + V3{ side * 0.10f, -0.26f, 0 } - knob);
            for (int pass = 0; pass < 4; pass++)
            {
                h.z = Unit(V3{ to.x * 0.75f, std::clamp(to.y, 0.10f, 0.42f), std::max(to.z, 0.25f) });
                const V3 up = Unit(ly * 1.0f + V3{ side * 0.30f, 0, 0 });
                h.y = Unit(up - h.z * Dot(up, h.z)), h.x = Cross(h.y, h.z);
                h.at = knob - ly * (g_cabin->knobHalf * 0.35f) + h.y * (g_cabin->knobHalf - kKnobHalf);
                reach(h.at + h.z * palm + h.y * 0.012f, 0.16f);
                to = Unit(elbow - h.at);
            }
            return h;
        };
        const float over = std::sin(kPi * away); // (between the two: lifted clear, the hand open)
        if (driver)
        {
            const Pose was = Taken(driver->side[k]);
            const auto ways = [&](V3 v) { return V3{ Dot(v, was.x), Dot(v, was.y), Dot(v, was.z) }; };
            const V3 w = ways(was.wrist - was.grip), f = ways(Unit(was.elbow - was.wrist));
            V3 h[3] = { thumb, o, n }, g = grip;
            for (int pass = 0; pass < 6; pass++)
            {
                reach(grip + h[0] * w.x + h[1] * w.y + h[2] * w.z, kLean);
                const V3 e = Unit(elbow - wrist);
                h[0] = thumb, h[1] = o, h[2] = n;
                TurnHand(h, f, { Dot(e, thumb), Dot(e, o), Dot(e, n) });
            }
            if (away > 0)
            {
                Held q = Between({ grip, h[0], h[1], h[2] }, onKnob(kPalm), away);
                g = q.at + n * (0.05f * over), h[0] = q.x, h[1] = q.y, h[2] = q.z;
            }
            reach(g + h[0] * w.x + h[1] * w.y + h[2] * w.z, kLean + 0.06f * away);
            SkinArm(out, *driver, k, { g, h[0], h[1], h[2], wrist, elbow, shoulder }, b);
            continue;
        }
        // on the rim: the hand stays much as it is on it, the palm outside and the knuckles away from him, and it is the wrist that
        // gives for the arm: rolled out a little, turned a little down
        Held hand;
        hand.at = grip, hand.closed = 1 - 0.8f * lift;
        V3 to = Unit(sits + V3{ side * 0.10f, -0.26f, 0 } - grip);
        for (int pass = 0; pass < 4; pass++)
        {
            const float out2 = std::atan2(Dot(to, o), std::max(Dot(to, n), 0.05f)), roll = std::clamp(out2 > 0 ? 0.10f + out2 * 0.45f : out2 * 0.85f + 0.10f, -1.15f, 0.36f);
            const V3 back2 = n * std::cos(roll) + o * std::sin(roll);
            const float yaw = std::clamp(std::atan2(Dot(to, thumb), std::max(Dot(to, back2), 0.05f)) * 0.75f, -0.42f, 0.42f);
            hand.z = back2 * std::cos(yaw) + thumb * std::sin(yaw), hand.x = thumb * std::cos(yaw) - back2 * std::sin(yaw), hand.y = Cross(hand.z, hand.x);
            reach(grip + hand.z * kPalm + hand.y * 0.012f, kLean);
            to = Unit(elbow - grip);
        }
        if (away > 0)
        {
            const Held on = onKnob(kPalm);
            Held q = Between(hand, on, away);
            q.at = q.at + n * (0.045f * over) + V3{ 0, 0.030f * over, 0 };
            q.on = away < 0.5f ? 0 : 1, q.closed = 1 - 0.85f * std::sin(kPi * std::clamp(g_shift.hand * 1.15f - 0.075f, 0.0f, 1.0f));
            hand = q;
            reach(hand.at + hand.z * kPalm + hand.y * 0.012f, kLean + 0.06f * away);
        }
        // the sleeves, and the glove with its gauntlet over the one's end
        out.push_back(Along(kUpper, kUpperLong, shoulder, elbow, hand.x, suit, Stuff::kCloth, 0.5f, b));
        out.push_back(Along(kFore, kForeLong, elbow, wrist, hand.x, suit, Stuff::kCloth, 0.5f, b));
        const auto ball = [&](V3 at2, float r) { out.push_back(Worn(kBallMesh, { r, 0, 0 }, { 0, r, 0 }, { 0, 0, r }, at2, suit, Stuff::kBare, 0.5f, b)); };
        ball(shoulder, 0.055f), ball(elbow, 0.0455f);
        const V3 cy = Unit(wrist - elbow), cx = Unit(hand.x - cy * Dot(hand.x, cy)), cz = Cross(cx, cy);
        out.push_back(Worn(kBallMesh, hand.x * 0.0275f, cy * 0.0260f, cz * 0.0225f, wrist, kGloveOut, Stuff::kSuede, 0.6f, b * 0.78f)); // (the wrist, whichever way it bends)
        out.push_back(Worn(kCuff, cx, cy, cz, wrist, kGloveOut, Stuff::kSuede, 0.6f, b));
        out.push_back(Worn(kStrap, cx, cy, cz, wrist, kTrim, Stuff::kCloth, 0.8f, b));
        const int mesh = k == 0 ? kGloveL : kGloveR;
        const dash::Part both[2] = { Worn(mesh, hand.x, hand.y, hand.z, hand.at, kGloveOut, Stuff::kSuede, 0.6f, b), Worn(mesh + 1, hand.x, hand.y, hand.z, hand.at, kGloveIn, Stuff::kLeather, 1.2f, b) };
        if (hand.on == 0 && hand.closed > 0.999f)
            out.push_back(both[0]), out.push_back(both[1]);
        else
            HandNow(out, both, hand, k == 1);
    }
}

// The legs: the hips where the seat has them, the right foot on the throttle or over on the brake with its heel where it is, the
// left on its rest or on the clutch. Under the wheel and the dashboard, so out of most of the light.
static void LegParts(std::vector<dash::Part>& out, float light)
{
    const auto& p = g_cabin->pedals;
    if (!p.any || !g_car.known)
        return;
    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const float* suit = g_cabin->arms.suit;
    const float middle = g_cabin->wheelAt.at[0];
    // the pads face the driver, 33 degrees from upright; how far off a pad's middle a sole is, and how much lower
    const V3 face{ 0, 0.548f, 0.836f }, up{ 0, 0.836f, -0.548f };
    const auto pad = [&](int k, float lower, float aside) { return OnPedal(k, V3{ p.at[k][0] + aside, p.at[k][1], p.at[k][2] } + face * 0.012f - up * lower); };
    struct Foot { V3 heel, ball; float roll; };
    // a heel on the floor, as far behind the ball of the foot as it is long
    const auto stand = [&](V3 ball, float x) {
        const float h = std::min(ball.y - p.floor, kBall * 0.93f);
        return V3{ x, p.floor + 0.004f, ball.z + std::sqrt(kBall * kBall - h * h) };
    };
    const auto mix = [](V3 a, V3 c, float t) { return a + (c - a) * t; };
    Foot foot[2];
    {
        // the left: its rest beside the clutch, or flat on the floor where there is none
        const V3 idle = p.rest ? V3{ p.restAt[0], p.restAt[1], p.restAt[2] } + face * 0.014f : V3{ middle - 0.185f, p.floor + 0.055f, p.at[2][2] + 0.02f };
        const float t = Smooth(g_feet.left.at);
        const V3 on = p.clutch ? pad(0, 0.012f, 0) : idle;
        const V3 heel = mix(stand(idle, idle.x + 0.005f), stand(on, on.x - 0.015f), t);
        foot[0] = { heel + V3{ 0, 0.020f, 0 } * std::sin(kPi * t), mix(idle, on, t) + face * (0.030f * std::sin(kPi * t)), 0 };
    }
    {
        // the right: the heel stays between the two, nearer the brake, and the foot turns over; on the brake its edge can blip the throttle
        const float t = Smooth(g_feet.right.at), blip = t * std::clamp(g_feet.pedal[2].at, 0.0f, 1.0f);
        const V3 gas = pad(2, 0.0f, -0.004f), brake = pad(1, 0.014f, 0.010f);
        const V3 heel = stand(V3{ gas.x, p.at[2][1] + 0.005f, p.at[2][2] + 0.010f }, p.at[2][0] - 0.022f);
        foot[1] = { heel + V3{ -0.030f, 0, 0.012f } * t, mix(gas, brake, t) + face * (0.028f * std::sin(kPi * t)), blip * 0.30f };
    }
    // the seat goes to where the legs are bent as a driver's are: more than the arms, less than sitting on a chair
    // Lower than a body of these lengths would have them: from the eye real ones look too high, and hide the wheel
    const float wheelLow = g_cabin->wheelAt.at[1] - g_cabin->rim * 0.92f;
    const float seatY = std::max({ std::min(g_cabin->wheelAt.at[1] - 0.345f, wheelLow - 0.150f), p.floor + 0.13f, p.seat ? std::min(p.seat + 0.030f, wheelLow - 0.100f) : 0.0f }), most = kThighLong + kShinLong, reach = most * 0.985f;
    const float kneeY = std::max({ std::min(wheelLow - 0.125f, seatY + 0.055f), p.floor + 0.19f, p.seat ? std::min(p.seat + 0.050f, wheelLow - 0.075f) : 0.0f }); // (its middle: a hand's width clear of the rim)
    for (int k = 0; k < 2; k++)
    {
        const float side = k == 0 ? -1.0f : 1.0f;
        const V3 heel = foot[k].heel, ahead = Unit(foot[k].ball - heel);
        // its ways: z from the toe to the heel, y out of the instep
        const V3 z = ahead * -1, x0 = Unit(Cross({ 0, 1, 0 }, z)), y0 = Cross(z, x0);
        const float c = std::cos(foot[k].roll), s = std::sin(foot[k].roll);
        const V3 x = x0 * c - y0 * s, y = y0 * c + x0 * s;
        const V3 ankle = heel + y * kAnkle.y + z * kAnkle.z;
        const V3 still = stand(k ? V3{ p.at[2][0], p.at[2][1], p.at[2][2] } : V3{ middle - 0.19f, p.at[2][1], p.at[2][2] }, 0); // (the hips do not go with the feet)
        const float drop = seatY - (p.floor + 0.09f), along = std::sqrt(std::max(reach * reach - drop * drop, 0.01f));
        const V3 hip{ middle + side * 0.085f, seatY, std::clamp(still.z - 0.05f + along, g_car.eye.z - 0.20f, g_car.eye.z + 0.16f) };
        // the knee: at its height, a shin's length from the ankle, a little out to its side; the thigh is as long as that leaves it
        const float rise = kneeY - ankle.y, flat = std::sqrt(std::max(kShinLong * kShinLong - rise * rise, 0.01f)), whole = std::max(hip.z - ankle.z, 0.30f);
        const V3 knee{ hip.x * 0.55f + ankle.x * 0.45f + side * 0.045f, kneeY, ankle.z + std::min(flat, whole * 0.55f) };
        const V3 across = V3{ 1, 0, 0 };
        out.push_back(Along(kThigh, kThighLong, hip, knee, across, suit, Stuff::kCloth, 0.5f, b * 0.80f));
        out.push_back(Along(kShin, kShinLong, knee, ankle, across, suit, Stuff::kCloth, 0.5f, b * 0.70f));
        out.push_back(Worn(kBallMesh, { 0.0635f, 0, 0 }, { 0, 0.0635f, 0 }, { 0, 0, 0.0605f }, knee, suit, Stuff::kCloth, 0.5f, b * 0.76f));
        out.push_back(Along(kShaft, 1, ankle, ankle + Unit(knee - ankle), across, kBootOut, Stuff::kSuede, 0.8f, b * 0.55f));
        out.push_back(Worn(kBoot, x, y, z, heel, kBootOut, Stuff::kSuede, 0.8f, b * 0.60f));
        out.push_back(Worn(kSole, x, y, z, heel, kSoleIs, Stuff::kPlastic, 0.8f, b * 0.60f));
    }
}

// The driver, a picture on: the change of gear, the pedals (his hands go with the wheel, in ArmParts)
static void StepDriver(bool shown)
{
    static LARGE_INTEGER last{};
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    g_step = last.QuadPart ? std::min(float(double(t.QuadPart - last.QuadPart) / double(f.QuadPart)), 0.1f) : 0.0f;
    last = t;
    if (g_arms.car != g_cabin.get())
        g_arms = {}, g_arms.car = g_cabin.get();
    StepShift(shown, g_arms.h[0].holding && g_arms.h[1].holding, g_step);
    StepPedals(GetTickCount64() - g_valuesAt.load() < 300, g_step);
}
