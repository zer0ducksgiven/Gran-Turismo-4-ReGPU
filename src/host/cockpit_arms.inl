// The driver: how he sits, holds the wheel, changes gear and works the pedals (included by cockpit_dash.cpp; his body:
// cockpit_body.inl). GT4 draws a flat black figure in closed cars and a rough one of a few triangles in open ones; ours is in their
// place in both. Each picture the shoulders stand where the car's eye says the driver sits, each hand holds the rim, and a two-bone
// reach (shoulder, elbow, wrist) bends the arm to it. The hands keep hold as the wheel turns, and past each one's comfortable reach
// it lets go and takes the rim again further round, one hand at a time (hand over hand), so a wheel turned 900 degrees is followed
// all the way; near the middle they come back to a quarter to three. A cabin's ini may move the shoulders (arms = <wider> <higher>
// <further back> [<arm length scale>]) or leave the driver out (arms = off). The motion is ours, made from first principles and
// from watching drivers.

constexpr float kKnobHalf = 0.0210f; // half a gear knob, as a hand closes on it
static const Hand3D& HandOf()
{
    static const Hand3D h = MakeHand3D();
    return h;
}
static Cloth g_sleeve[2], g_leg[2]; // a race suit's, and a leather jacket's or a pair of trousers'

static void KeepOrder(int n, const std::vector<uint16_t>& order, size_t verts) // (its points: another mesh's, or new each picture)
{
    Mesh none;
    none.i = order;
    Keep(n, none);
    g_range[n].verts = uint32_t(verts);
}
static void MakeArmMeshes()
{
    const ULONGLONG t0 = GetTickCount64();
    const Hand3D& hand = HandOf();
    for (int k = 0; k < 3; k++)
    {
        std::vector<uint16_t> order = hand.order[k];
        KeepOrder(kHandL + k, order, hand.m.v.size());
        for (size_t t = 0; t + 2 < order.size(); t += 3) // (the right one is its mirror image)
            std::swap(order[t + 1], order[t + 2]);
        KeepOrder(kHandR + k, order, hand.m.v.size());
    }
    KeepOrder(kClothPlain, ClothOrder(false), size_t(kHalf) * kAround), KeepOrder(kClothStripe, ClothOrder(true), size_t(kHalf) * kAround);
    const float arm[2][6] = { { 0.066f, 0.058f, 0.052f, 0.050f, 0.046f, 0.0275f }, { 0.070f, 0.063f, 0.057f, 0.055f, 0.051f, 0.0400f } };
    const float leg[2][6] = { { 0.092f, 0.083f, 0.068f, 0.066f, 0.064f, 0.049f }, { 0.094f, 0.086f, 0.073f, 0.072f, 0.070f, 0.060f } };
    for (int v = 0; v < 2; v++)
        g_sleeve[v] = MakeCloth(kUpperLong, kForeLong, arm[v], v ? 0.0065f : 0.0050f, 0.012f, 1.0f + 3 * float(v)), g_leg[v] = MakeCloth(kThighLong, kShinLong, leg[v], v ? 0.0070f : 0.0060f, 0.010f, 5.0f + 3 * float(v));
    // the glove's gauntlet, over the sleeve's end: along y, metres; its edge is rolled. And the strap round the wrist
    Keep(kGauntlet, Turned({ { -0.082f, 0.0385f, 0.0350f }, { -0.085f, 0.0420f, 0.0385f }, { -0.082f, 0.0432f, 0.0395f }, { -0.070f, 0.0418f, 0.0380f }, { -0.040f, 0.0372f, 0.0325f }, { -0.016f, 0.0338f, 0.0276f }, { -0.004f, 0.0328f, 0.0262f }, { -0.001f, 0.0310f, 0.0244f } }, 28));
    Keep(kStrap, Turned({ { -0.037f, 0.0362f, 0.0310f }, { -0.036f, 0.0384f, 0.0334f }, { -0.017f, 0.0358f, 0.0296f }, { -0.016f, 0.0332f, 0.0270f } }, 28));
    // a jacket's knitted cuff
    Keep(kKnit, Turned({ { -0.064f, 0.0370f, 0.0345f }, { -0.060f, 0.0392f, 0.0364f }, { -0.040f, 0.0360f, 0.0322f }, { -0.022f, 0.0345f, 0.0290f }, { -0.017f, 0.0350f, 0.0294f }, { -0.014f, 0.0325f, 0.0265f } }, 132, 33, 0.0007f));
    const auto both = [](int n, Shape3D s) {
        Keep(n, s.m);
        KeepOrder(n + 1, s.other, s.m.v.size()), g_range[n + 1].mesh = g_range[n].mesh;
    };
    both(kBootMesh, Boot()), both(kTrunkMesh, Trunk());
    Log("driver: %zu points to a hand, made in %llu ms", hand.m.v.size(), GetTickCount64() - t0);
}

// --- the hands on the rim. Angles round the wheel (degrees) as the driver sees it: 0 at the top, + to the left; turn + left.
struct Hand
{
    float on = 0;        // holding: where on the wheel (the wheel's own angle), so where it is now is on + turn
    bool holding = true;
    float from = 0, to = 0, t = 0, take = 0; // moving: from this place (as it is round the car) to `to` on the wheel, t of take seconds
    float home = 0, lo = 0, hi = 0;          // where it rests, and how far round it reaches while holding
    Curl held, now;                          // its fingers on the wheel where it holds it (or is about to), and as they are
    Into laid;                               // where it was on the wheel when `held` was found (its ways all 0: not yet)
    float since = 1, shaped = 0;             // seconds since then, and since its points were made: 60 times a second is enough, 120 as it lets go
    float laidTo = 1e9f;                     // the same, about to take hold: where on the wheel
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

// A hand on the wheel `on` degrees from its top (the wheel's own angle), in the wheel's space; rim: its radius there
static Into HoldAt(int k, float on, float& rim)
{
    const float a = on * kPi / 180, way = std::fmod(on + 3600.0f, 360.0f) / 5;
    const int w = int(way) % 72;
    rim = g_cabin->rimBy[w] + (g_cabin->rimBy[(w + 1) % 72] - g_cabin->rimBy[w]) * (way - std::floor(way));
    const V3 o{ -std::sin(a), std::cos(a), 0 }, n{ 0, 0, 1 };
    const float roll = 0.28f, yaw = k ? 0.42f : -0.42f; // (as the arm has it there, about: ArmParts)
    Into q;
    q.o = o * (rim + g_cabin->rimHalf - kRimHalf) + n * g_cabin->rimAt;
    const V3 thumb{ std::cos(a), std::sin(a), 0 }, back = n * std::cos(roll) + o * std::sin(roll);
    q.z = back * std::cos(yaw) + thumb * std::sin(yaw), q.x = thumb * std::cos(yaw) - back * std::sin(yaw), q.y = Cross(q.z, q.x);
    return q;
}
static float HoldThere(int k, float on, Curl& curl)
{
    float rim;
    const Into q = HoldAt(k, on, rim);
    return Grasp(*g_cabin->wheelNear, q, k ? -1.0f : 1.0f, rim, curl);
}
// The best place for a hand near one: the spokes least in its fingers' way
static float ClearOf(int k, float on)
{
    if (!g_cabin->wheelNear)
        return on;
    float best = 1e9f, there = on;
    for (float by = -15; by <= 15; by += 5)
    {
        Curl c;
        if (const float poor = HoldThere(k, on + by, c) + std::fabs(by) * 0.012f; poor < best)
            best = poor, there = on + by;
    }
    return there;
}
// Where the hands rest on this wheel: a quarter to three, or a little off it for the spokes
static float RestAt()
{
    float best = 1e9f, at = kHome;
    for (float by = -6; g_cabin->wheelNear && by <= 18; by += 3)
    {
        Curl l, r;
        if (const float poor = HoldThere(0, kHome + by, l) + HoldThere(1, -kHome - by, r) + std::fabs(by) * 0.012f; poor < best)
            best = poor, at = kHome + by;
    }
    return at;
}

// Step the hands to the wheel's turn now (degrees), dt seconds on. away: the one at the gear lever (-1: neither); it comes back to where it rests
static void StepHands(float turn, float dt, int away)
{
    Arms& A = g_arms;
    if (!A.set)
    {
        const float rest = RestAt();
        A.h[0] = { rest, true, 0, 0, 0, 0, rest, -35, 142 };
        A.h[1] = { -rest, true, 0, 0, 0, 0, -rest, -142, 35 };
        for (Hand& h : A.h)
            h.on = g_cabin->shaped ? h.home : h.home - turn;
        A.turn = turn, A.set = true;
    }
    if (g_cabin->shaped) // (a hand has its place on such a wheel and goes round with it; the other one's stays when it is at the lever)
    {
        for (Hand& h : A.h)
            h.holding = true, h.on = h.home;
        A.turn = turn;
        return;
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
                h.holding = false, h.from = at, h.to = std::clamp(ClearOf(k, target - turn) + turn, h.lo + 8, h.hi - 8) - turn, h.t = 0, h.take = 0.24f + std::fabs(target - at) / 700.0f;
                continue;
            }
            h.on = limit - turn; // (no room yet: it slides on the rim)
            continue;
        }
        // near the middle and still, the hands go back to where they rest, one at a time
        if (std::fabs(turn) < 25 && std::fabs(moved) < 0.6f && o.holding && 1 - k != away && now - A.still > 350 && std::fabs(at - h.home) > 28 && (k == 0 || std::fabs(o.on + turn - o.home) <= 28))
        {
            h.holding = false, h.from = at, h.to = ClearOf(k, h.home - turn), h.t = 0, h.take = 0.30f + std::fabs(h.home - at) / 600.0f;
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

// How a hand is held: where what it holds has its middle, the hand's own ways (cockpit_body.inl), how far it is closed (0..1)
struct Held { V3 at, x, y, z; float closed = 1; };
static Held Between(const Held& a, const Held& b, float t)
{
    Held h;
    h.at = a.at + (b.at - a.at) * t;
    h.z = Unit(a.z + (b.z - a.z) * t);
    const V3 y = a.y + (b.y - a.y) * t;
    h.y = Unit(y - h.z * Dot(y, h.z)), h.x = Cross(h.y, h.z);
    return h;
}
// A hand's points now, as the meshes have them (40 bytes each): its fingers as they lie on the wheel, opened as it lets go, and led
// from one to the other without a jerk; `knob` of the way (0..1) from there to round a gear knob. arm: its forearm's way
static const std::vector<uint8_t>& HandPoints(int k, Hand& h, float closed, float knob, V3 arm)
{
    static std::vector<uint8_t> shape[2];
    static HandPose made[2];
    static const void* of[2] = {};
    const bool fresh = of[k] != g_cabin.get();
    const float part = fresh ? 1.0f : 1 - std::exp(-std::min(g_step, 0.1f) * 20);
    const auto to = [&](float& now, float want) { now += (want - now) * part; };
    if (!g_cabin->wheelNear) // (a round rim, for all that is known of it)
    {
        for (int f = 0; f < 4; f++)
            for (int b = 0; b < 3; b++)
            {
                static const float round[3] = { 62, 84, 40 };
                h.held.bend[f][b] = round[b];
            }
        h.held.thumb = 0.8f, h.held.lift = 0, h.held.rim = g_cabin->rim;
    }
    for (int f = 0; f < 4; f++)
        for (int b = 0; b < 3; b++)
        {
            const float held = h.held.bend[f][b], open = std::min(held, kLoose[b]);
            to(h.now.bend[f][b], open + (held - open) * closed);
        }
    to(h.now.thumb, h.held.thumb * closed), to(h.now.lift, h.held.lift), to(h.now.rim, h.held.rim);
    HandPose now = PoseOf(h.now);
    if (knob > 0)
        now = Mix(now, PoseRound(kKnobHalf, closed), knob);
    now.arm = arm;
    h.shaped += g_step;
    if (fresh || shape[k].empty() || (Apart(now, made[k]) > 0.0003f && h.shaped > (h.holding && knob <= 0 ? 0.016f : 0.008f)))
    {
        const Hand3D& hand = HandOf();
        shape[k].resize(hand.m.v.size() * 40);
        BendHand(hand, now, k ? -1.0f : 1.0f, shape[k].data());
        h.shaped = 0, made[k] = now, of[k] = g_cabin.get();
    }
    return shape[k];
}
// Points made this picture, for parts to stand on; UINT32_MAX: no room
static uint32_t Figure(const uint8_t* points, size_t bytes)
{
    if (g_figure.size() + bytes + 64 > (4u << 20))
        return UINT32_MAX;
    const uint32_t at = dash::kFigureAt + uint32_t(g_figure.size());
    g_figure.insert(g_figure.end(), points, points + bytes);
    g_figure.resize((g_figure.size() + 15) & ~size_t(15));
    return at;
}
// What he wears: a race suit in the cabin's colour with a white stripe, light gloves dark inside and boots; or a brown leather
// jacket, grey trousers, tan gloves and brown shoes
using Stuff = cabin::Live;
struct Cloth3 { float rgb[3]; uint8_t stuff; float gloss; };
struct Outfit { Cloth3 suit, stripe, legs, legStripe, glove[3], strap, boot, sole, belt; }; // glove: its back, its inside, the panel
static Outfit Wears()
{
    static constexpr Outfit kRace{ { { 0.105f, 0.125f, 0.190f }, Stuff::kCloth, 0.5f }, { { 0.27f, 0.27f, 0.28f }, Stuff::kCloth, 0.5f }, { {}, Stuff::kCloth, 0.5f }, { { 0.27f, 0.27f, 0.28f }, Stuff::kCloth, 0.5f },
        { { { 0.25f, 0.25f, 0.26f }, Stuff::kSuede, 0.6f }, { { 0.070f, 0.070f, 0.075f }, Stuff::kSuede, 0.8f }, { {}, Stuff::kCloth, 0.7f } },
        { { 0.075f, 0.080f, 0.095f }, Stuff::kCloth, 0.8f }, { { 0.12f, 0.12f, 0.13f }, Stuff::kSuede, 0.8f }, { { 0.035f, 0.035f, 0.037f }, Stuff::kPlastic, 0.8f }, { { 0.05f, 0.05f, 0.055f }, Stuff::kCloth, 0.7f } };
    static constexpr Outfit kPeriod{ { { 0.088f, 0.050f, 0.031f }, Stuff::kLeather, 2.0f }, { { 0.088f, 0.050f, 0.031f }, Stuff::kLeather, 2.0f }, { { 0.085f, 0.086f, 0.092f }, Stuff::kCloth, 0.4f }, { { 0.085f, 0.086f, 0.092f }, Stuff::kCloth, 0.4f },
        { { { 0.185f, 0.122f, 0.074f }, Stuff::kLeather, 1.4f }, { { 0.150f, 0.095f, 0.056f }, Stuff::kLeather, 1.2f }, { { 0.120f, 0.078f, 0.048f }, Stuff::kCloth, 0.7f } },
        { { 0.050f, 0.036f, 0.030f }, Stuff::kCloth, 0.4f }, { { 0.070f, 0.038f, 0.022f }, Stuff::kLeather, 2.4f }, { { 0.030f, 0.022f, 0.018f }, Stuff::kPlastic, 0.8f }, { { 0.040f, 0.026f, 0.018f }, Stuff::kLeather, 1.5f } };
    if (g_cabin->vintage)
        return kPeriod;
    Outfit o = kRace;
    std::copy_n(g_cabin->arms.suit, 3, o.suit.rgb);
    std::copy_n(o.suit.rgb, 3, o.legs.rgb), std::copy_n(o.suit.rgb, 3, o.glove[2].rgb);
    return o;
}
static dash::Part Worn(int mesh, const Frame& f, const Cloth3& is, float b)
{
    dash::Part p;
    const Range& g = g_range[mesh];
    p.mesh = g.mesh, p.index = g.index, p.verts = g.verts, p.indices = g.indices;
    const float rows[3][4] = { { f.x.x, f.y.x, f.z.x, f.o.x }, { f.x.y, f.y.y, f.z.y, f.o.y }, { f.x.z, f.y.z, f.z.z, f.o.z } };
    std::memcpy(p.at, rows, sizeof rows);
    for (int k = 0; k < 3; k++)
        p.dark[k] = 30 * b * is.rgb[k], p.key[k] = 150 * b * is.rgb[k], p.fill[k] = 62 * b * is.rgb[k], p.shine[k] = 5 * b * is.gloss;
    p.figure = true, p.cabin = true; // (its depth among the cabin's)
    p.stuff = is.stuff, p.gloss = is.gloss;
    return p;
}
// A sleeve or a leg from its root over its joint to its end
static void Clothe(std::vector<dash::Part>& out, const Cloth& c, V3 root, V3 joint, V3 end, V3 sideA, V3 sideB, const Cloth3& is, const Cloth3& stripe, const float (&b)[2])
{
    static std::vector<uint8_t> points(size_t(2 * kHalf) * kAround * 40);
    Frame own[2];
    LayCloth(c, root, joint, end, sideA, sideB, own, points.data());
    const uint32_t at = Figure(points.data(), points.size());
    if (at == UINT32_MAX)
        return;
    for (int half = 0; half < 2; half++)
        for (const int mesh : { kClothPlain, kClothStripe })
        {
            dash::Part p = Worn(mesh, own[half], mesh == kClothStripe ? stripe : is, b[half]);
            p.mesh = at + uint32_t(half) * uint32_t(kHalf * kAround * 40);
            out.push_back(p);
        }
}

static float g_hipZ = -10; // where LegParts has his hips
// The arms' parts: the wheel's middle, its axes unturned (x right, u up along it, n towards the driver), its turn (radians, +
// left), the rim's radius (its middle line), the eye
static void ArmParts(std::vector<dash::Part>& out, V3 c, V3 x, V3 u, V3 n, float turnRad, float rim, V3 eye, const cabin::Cabin::ArmsAt& set, float light)
{
    static const bool trace = std::getenv("GT4_HAND_LOG") != nullptr;
    const float turn = turnRad * 180 / kPi;
    // the hand nearer the lever goes to it
    V3 foot;
    LeverFoot(foot);
    const int shifts = g_shift.can ? (foot.x < c.x ? 0 : 1) : -1;
    const float gone = shifts >= 0 ? Smooth(g_shift.hand) : 0.0f;
    StepHands(turn, g_step, g_shift.hand > 0 ? shifts : -1);

    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const Outfit wears = Wears();
    // How he sits: from car to car the wheel is 23 to 83 cm before the eyes, so the shoulders go along the seat until the arms
    // are bent as a driver's are with the hands at rest (within 12 cm forward, 12 back), then the arms are longer: a shoulder
    // further forward showed its round end to who looked down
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
    const float kNear = 0.44f, kFar = 0.54f, kLean = 0.10f; // (kLean: how much further forward a shoulder goes to reach)
    float back = 0;
    while (rest(back) > kFar && back > -0.12f)
        back -= 0.005f;
    while (rest(back) < kNear && back < 0.12f)
        back += 0.005f;
    const float scale = set.scale * std::clamp(rest(back) / kFar, 1.0f, 1.20f), upperLen = kUpperLong * scale, foreLen = kForeLong * scale;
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
        const V3 grip = c + o * ((here + g_cabin->rimHalf - kRimHalf) * (1 - 0.10f * lift)) + n * (0.055f * lift);
        // the shoulder: beside and under the eyes, a little behind them
        const V3 sits = seat(side) + V3{ side * set.shift[0], set.shift[1], back + set.shift[2] };
        V3 shoulder = sits, elbow, wrist;
        const V3 low{ side * 0.22f, -0.45f, 0.05f }; // (the elbows hang)
        const V3 thumb = tangent * -1;
        // from a wrist to the shoulder, which leans forward as far as it must to reach, and the elbow between
        const auto reach = [&](V3 to, float lean) {
            const V3 d = to - sits;
            wrist = to, shoulder = sits + Unit(d) * std::clamp(std::sqrt(Dot(d, d)) - (upperLen + foreLen) * 0.985f, 0.0f, lean);
            shoulder.z = std::max(shoulder.z, std::min(sits.z, eye.z - 0.05f));
            const V3 left = wrist - shoulder;
            const float longer = std::max(1.0f, std::sqrt(Dot(left, left)) / ((upperLen + foreLen) * 0.985f));
            elbow = Elbow(shoulder, wrist, shoulder + low, upperLen * longer, foreLen * longer);
        };
        // the hand on the knob, from above: the palm over it, the fingers down its far side
        const auto onKnob = [&](float palm) {
            V3 lx, ly, lz;
            LeverWays(lx, ly, lz);
            const V3 knob = foot + lx * g_cabin->knob[0] + ly * g_cabin->knob[1] + lz * g_cabin->knob[2];
            Held h;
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
        // its fingers on the wheel as it is there; on its way to another place, as they will be
        Hand& mine = g_arms.h[k];
        if (g_cabin->wheelNear)
        {
            if (away > 0 ? away < 0.5f && g_shift.hand < 1 : !mine.holding)
            {
                if (const float to2 = away > 0 ? (g_cabin->shaped ? mine.home : mine.home - turn) : mine.to; (away > 0 || mine.t > mine.take * 0.4f) && std::fabs(to2 - mine.laidTo) > 0.5f)
                    HoldThere(k, to2, mine.held), mine.laidTo = to2, mine.laid = {};
            }
            else if (away <= 0)
            {
                if (static ULONGLONG at2[2] = {}; trace && GetTickCount64() - at2[k] > 1000)
                    at2[k] = GetTickCount64(), Log("hand %d: home %.0f on %.0f turn %.1f roll %.2f yaw %.2f bends %.0f %.0f %.0f %.0f thumb %.1f lift %.3f", k, mine.home, mine.on, turn, std::atan2(Dot(hand.z, o), Dot(hand.z, n)), std::asin(Dot(hand.z, thumb)),
                        mine.now.bend[0][0] + mine.now.bend[0][1] + mine.now.bend[0][2], mine.now.bend[1][0] + mine.now.bend[1][1] + mine.now.bend[1][2], mine.now.bend[2][0] + mine.now.bend[2][1] + mine.now.bend[2][2], mine.now.bend[3][0] + mine.now.bend[3][1] + mine.now.bend[3][2], mine.now.thumb, mine.now.lift);
                const V3 wx = x * std::cos(turnRad) + u * std::sin(turnRad), wy = u * std::cos(turnRad) - x * std::sin(turnRad), from = hand.at - (c - n * g_cabin->rimAt);
                const auto in = [&](V3 v) { return V3{ Dot(v, wx), Dot(v, wy), Dot(v, n) }; };
                const Into q{ in(from), in(hand.x), in(hand.y), in(hand.z) };
                const auto moved = [](V3 a2, V3 b2) { return Dot(a2 - b2, a2 - b2); };
                mine.since += g_step;
                if (mine.since > 0.016f && (moved(q.o, mine.laid.o) > 0.0008f * 0.0008f || std::max({ moved(q.x, mine.laid.x), moved(q.y, mine.laid.y), moved(q.z, mine.laid.z) }) > 0.015f * 0.015f)) // (0.8 mm, 0.9 degrees)
                    Grasp(*g_cabin->wheelNear, q, side < 0 ? 1.0f : -1.0f, here, mine.held), mine.laid = q, mine.laidTo = 1e9f, mine.since = 0;
            }
        }
        if (away > 0)
        {
            const Held on = onKnob(kPalm);
            Held q = Between(hand, on, away);
            q.at = q.at + n * (0.045f * over) + V3{ 0, 0.030f * over, 0 };
            q.closed = 1 - 0.85f * std::sin(kPi * std::clamp(g_shift.hand * 1.15f - 0.075f, 0.0f, 1.0f));
            hand = q;
            reach(hand.at + hand.z * kPalm + hand.y * 0.012f, kLean + 0.06f * away);
        }
        // the sleeve, its end under the glove's gauntlet or in a knitted cuff over the glove's
        const V3 cy = Unit(wrist - elbow), cx = Unit(hand.x - cy * Dot(hand.x, cy));
        const Frame cuff{ wrist, cx, cy, Cross(cx, cy) };
        Clothe(out, g_sleeve[g_cabin->vintage], shoulder, elbow, wrist - cy * (g_cabin->vintage ? 0.052f : 0.034f), { side, 0.25f, 0 }, hand.y, wears.suit, wears.stripe, { b, b });
        if (g_cabin->vintage)
            out.push_back(Worn(kKnit, cuff, wears.strap, b));
        else
            out.push_back(Worn(kGauntlet, cuff, wears.glove[0], b)), out.push_back(Worn(kStrap, cuff, wears.strap, b));
        const V3 arm = Unit(elbow - wrist);
        const std::vector<uint8_t>& points = HandPoints(k, mine, hand.closed, Ramp(0.25f, 0.80f, away), Unit({ Dot(arm, hand.x) * (k ? -1.0f : 1.0f), Dot(arm, hand.y), Dot(arm, hand.z) }));
        if (const uint32_t at2 = Figure(points.data(), points.size()); at2 != UINT32_MAX)
            for (int c2 = 0; c2 < 3; c2++)
            {
                dash::Part p = Worn((k ? kHandR : kHandL) + c2, { hand.at, hand.x, hand.y, hand.z }, wears.glove[c2], b);
                p.mesh = at2, out.push_back(p);
            }
    }
    // his trunk, from between his hips to his shoulders
    const V3 top = seat(0) + V3{ 0, set.shift[1] - 0.012f, back + set.shift[2] };
    const auto& ped = g_cabin->pedals;
    const V3 hips{ g_cabin->wheelIs.at[0], (ped.any && ped.seat > 0 ? ped.seat + 0.085f : std::min(top.y - 0.40f, g_cabin->wheelIs.at[1] - 0.28f)), std::max(top.z - 0.02f, g_hipZ) };
    const V3 spine = top - hips, sy = spine * (1 / kTrunk), sx{ 1, 0, 0 }, sz = Unit(Cross(sx, spine));
    if (spine.y > 0.2f)
        out.push_back(Worn(kTrunkMesh, { hips, sx, sy, sz }, wears.suit, b * 0.9f)), out.push_back(Worn(kBelt, { hips, sx, sy, sz }, wears.belt, b * 0.9f));
}

// The legs: the hips where the seat has them, the right foot on the throttle or over on the brake with its heel where it is, the
// left on its rest or on the clutch. Under the wheel and the dashboard, so out of most of the light.
static void LegParts(std::vector<dash::Part>& out, float light)
{
    const auto& p = g_cabin->pedals;
    g_hipZ = -10;
    if (!p.any || !g_car.known)
        return;
    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const Outfit wears = Wears();
    const float middle = g_cabin->wheelIs.at[0];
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
    const float wheelLow = g_cabin->wheelIs.at[1] - g_cabin->rim * 0.92f;
    const float seatY = std::max({ std::min(g_cabin->wheelIs.at[1] - 0.345f, wheelLow - 0.150f), p.floor + 0.13f, p.seat ? std::min(p.seat + 0.030f, wheelLow - 0.100f) : 0.0f }), most = kThighLong + kShinLong, reach = most * 0.985f;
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
        g_hipZ = hip.z - 0.02f;
        const V3 shin = Unit(knee - ankle), out2{ side, 0, 0 };
        Clothe(out, g_leg[g_cabin->vintage], hip, knee, ankle + shin * (g_cabin->vintage ? 0.030f : 0.055f), out2, out2, wears.legs, wears.legStripe, { b * 0.80f, b * 0.70f });
        out.push_back(Worn(kBootMesh, { heel, x, y, z }, wears.boot, b * 0.60f)), out.push_back(Worn(kSole, { heel, x, y, z }, wears.sole, b * 0.60f));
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
