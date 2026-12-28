// The driver's body: his hands, sleeves, legs, boots and trunk (included by cockpit_dash.cpp before cockpit_arms.inl, which has him
// sit and drive). All of it is made here, from numbers: nothing of it is taken from GT4. What bends in many places (a hand) is
// sculpted once out of round bones run together and then bent on its joints; a sleeve or a trouser leg is laid round its bones
// each time they move, with the folds its cloth has.

// --- sculpting: a surface out of a function that says how far a point is from it (below 0: inside)
static float Mix(float a, float b, float t) { return a + (b - a) * t; }
static V3 Mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
static float Ramp(float a, float b, float v)
{
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
static float Length(V3 a) { return std::sqrt(Dot(a, a)); }
static float Joined(float a, float b, float k) // the two run together, over about k
{
    const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
static float ToBone(V3 p, V3 a, V3 b, float ra, float rb) // a round bone, thicker at one end
{
    const V3 d = b - a, q = p - a;
    const float t = std::clamp(Dot(q, d) / std::max(Dot(d, d), 1e-12f), 0.0f, 1.0f);
    return Length(q - d * t) - (ra + (rb - ra) * t);
}
static float Grain(float x, float y, float z) // smooth noise, -1 to 1
{
    const auto at = [](int i, int j, int k) {
        uint32_t n = uint32_t(i) * 374761393u + uint32_t(j) * 668265263u + uint32_t(k) * 2147483647u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return float((n ^ (n >> 16)) & 0xFFFF) / 32767.5f - 1;
    };
    const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
    const int i = int(fx), j = int(fy), k = int(fz);
    const auto s = [](float t) { return t * t * (3 - 2 * t); };
    const float u = s(x - fx), v = s(y - fy), w = s(z - fz);
    const auto row = [&](int b, int c) { return Mix(at(i, b, c), at(i + 1, b, c), u); };
    return Mix(Mix(row(j, k), row(j + 1, k), v), Mix(row(j, k + 1), row(j + 1, k + 1), v), w);
}
// The surface between lo and hi, its points about `cell` apart: normals outwards, shorter where it is shut in (a soft shadow)
template <class F> static Mesh Sculpted(F&& f, V3 lo, V3 hi, float cell, float shade = 1)
{
    Mesh m;
    constexpr int kBlock = 4;
    const float size[3] = { hi.x - lo.x, hi.y - lo.y, hi.z - lo.z };
    int n[3];
    for (int k = 0; k < 3; k++)
        n[k] = (int(std::ceil(size[k] / cell / kBlock)) * kBlock) + 1;
    const auto id = [&](int x, int y, int z) { return (size_t(z) * n[1] + y) * n[0] + x; };
    const auto place = [&](int x, int y, int z) { return lo + V3{ float(x), float(y), float(z) } * cell; };
    std::vector<float> d(size_t(n[0]) * n[1] * n[2], 1);
    // only in the blocks the surface can be in
    for (int z = 0; z + 1 < n[2]; z += kBlock)
        for (int y = 0; y + 1 < n[1]; y += kBlock)
            for (int x = 0; x + 1 < n[0]; x += kBlock)
            {
                const float mid = f(place(x, y, z) + V3{ 1, 1, 1 } * (cell * kBlock / 2));
                const bool close = std::fabs(mid) < cell * (kBlock * 0.5f * 1.733f + 1.2f);
                for (int c = z; c <= z + kBlock; c++)
                    for (int b = y; b <= y + kBlock; b++)
                        for (int a = x; a <= x + kBlock; a++)
                            if (float& v = d[id(a, b, c)]; close ? v == 1 || v == -1 : v == 1)
                                v = close ? f(place(a, b, c)) : mid < 0 ? -1.0f : 1.0f;
            }
    std::vector<int> at(d.size(), -1);
    for (int z = 0; z + 1 < n[2]; z++)
        for (int y = 0; y + 1 < n[1]; y++)
            for (int x = 0; x + 1 < n[0]; x++)
            {
                float v[8];
                int in = 0;
                for (int k = 0; k < 8; k++)
                    v[k] = d[id(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2))], in += v[k] < 0;
                if (in == 0 || in == 8)
                    continue;
                V3 sum;
                int many = 0;
                for (int a = 0; a < 8; a++)
                    for (const int bit : { 1, 2, 4 })
                        if (const int b = a | bit; b != a && (v[a] < 0) != (v[b] < 0))
                        {
                            const float t = v[a] / (v[a] - v[b]);
                            V3 q{ float(a & 1), float(a >> 1 & 1), float(a >> 2) };
                            (bit == 1 ? q.x : bit == 2 ? q.y : q.z) += t;
                            sum = sum + q, many++;
                        }
                at[id(x, y, z)] = int(m.v.size());
                m.v.push_back({ place(x, y, z) + sum * (cell / float(many)), 0, 0, {} });
            }
    const auto quad = [&](int a, int b, int c, int e, bool turn) {
        if (a < 0 || b < 0 || c < 0 || e < 0)
            return;
        if (turn)
            std::swap(b, e);
        for (const int k : { a, b, c, a, c, e })
            m.i.push_back(uint16_t(k));
    };
    for (int z = 1; z + 1 < n[2]; z++)
        for (int y = 1; y + 1 < n[1]; y++)
            for (int x = 1; x + 1 < n[0]; x++)
            {
                const bool in = d[id(x, y, z)] < 0;
                if ((d[id(x + 1, y, z)] < 0) != in)
                    quad(at[id(x, y - 1, z - 1)], at[id(x, y, z - 1)], at[id(x, y, z)], at[id(x, y - 1, z)], !in);
                if ((d[id(x, y + 1, z)] < 0) != in)
                    quad(at[id(x - 1, y, z - 1)], at[id(x - 1, y, z)], at[id(x, y, z)], at[id(x, y, z - 1)], !in);
                if ((d[id(x, y, z + 1)] < 0) != in)
                    quad(at[id(x - 1, y - 1, z)], at[id(x, y - 1, z)], at[id(x, y, z)], at[id(x - 1, y, z)], !in);
            }
    for (Vertex& v : m.v)
    {
        const float e = cell * 0.4f;
        V3 g;
        for (int pass = 0; pass < 2; pass++) // (on the very surface)
        {
            g = Unit({ f(v.p + V3{ e, 0, 0 }) - f(v.p - V3{ e, 0, 0 }), f(v.p + V3{ 0, e, 0 }) - f(v.p - V3{ 0, e, 0 }), f(v.p + V3{ 0, 0, e }) - f(v.p - V3{ 0, 0, e }) });
            if (pass == 0)
                v.p = v.p - g * std::clamp(f(v.p), -cell, cell);
        }
        float shut = 0, weight = 1;
        for (int k = 1; k <= 4; k++, weight *= 0.62f)
        {
            const float far2 = cell * 1.5f * float(k);
            shut += std::max(far2 - f(v.p + g * far2), 0.0f) / far2 * weight;
        }
        v.n = g * std::clamp(1.0f - shut * 0.55f * shade, 0.30f, 1.0f);
    }
    return m;
}
// Every triangle cut where g, a number each point has, goes through `level`: a clean edge between two colours
static void Cut(Mesh& m, std::vector<float>& g, float level, std::vector<float>* other = nullptr)
{
    std::map<std::pair<int, int>, int> made;
    std::vector<uint16_t> out;
    const auto on = [&](int a, int b) {
        const std::pair<int, int> key{ std::min(a, b), std::max(a, b) };
        const auto [it, fresh] = made.try_emplace(key, int(m.v.size()));
        if (fresh)
        {
            const float t = std::clamp((level - g[size_t(a)]) / (g[size_t(b)] - g[size_t(a)]), 0.02f, 0.98f);
            const Vertex &p = m.v[size_t(a)], &q = m.v[size_t(b)];
            const V3 n = Mix(p.n, q.n, t);
            m.v.push_back({ Mix(p.p, q.p, t), 0, 0, Unit(n) * Mix(Length(p.n), Length(q.n), t) });
            g.push_back(level);
            if (other)
                other->push_back(Mix((*other)[size_t(a)], (*other)[size_t(b)], t));
        }
        return it->second;
    };
    for (size_t t = 0; t + 2 < m.i.size(); t += 3)
    {
        const int c[3] = { m.i[t], m.i[t + 1], m.i[t + 2] };
        bool over[3];
        int many = 0;
        for (int k = 0; k < 3; k++)
            over[k] = g[size_t(c[k])] > level, many += over[k];
        const auto put = [&](int a, int b, int d) { out.push_back(uint16_t(a)), out.push_back(uint16_t(b)), out.push_back(uint16_t(d)); };
        if (many == 0 || many == 3)
        {
            put(c[0], c[1], c[2]);
            continue;
        }
        int k = 0; // the corner on its own
        while (over[k] != (many == 1))
            k++;
        const int a = c[k], b = c[(k + 1) % 3], d = c[(k + 2) % 3], ab = on(a, b), ad = on(a, d);
        put(a, ab, ad), put(ab, b, d), put(ab, d, ad);
    }
    m.i = std::move(out);
}

// --- a hand. A left one about something round and long (the wheel's rim, a gear knob) whose middle is at 0 and which lies along
// x: the thumb's end is +x, z goes to the wrist, y out of the back of the hand
constexpr float kPalm = 0.094f, kRimHalf = 0.0155f; // from the rim's middle to the wrist; half the rim's thickness
// its knuckles (the little finger's first), its fingers' bones and how thick they are; how far each joint is bent in an open
// hand, and the furthest it goes; the thumb's thickness: at its root, its knuckle, its joint, its end
static const float kKnuckle[4][3] = { { -0.0305f, 0.0235f, 0.0060f }, { -0.0105f, 0.0270f, -0.0010f }, { 0.0105f, 0.0285f, -0.0030f }, { 0.0310f, 0.0270f, 0.0000f } };
static const float kBone[4][3] = { { 0.034f, 0.021f, 0.018f }, { 0.043f, 0.027f, 0.021f }, { 0.046f, 0.030f, 0.021f }, { 0.043f, 0.026f, 0.020f } };
static const float kThick[4] = { 0.0088f, 0.0099f, 0.0104f, 0.0102f }, kLoose[3] = { 14, 24, 14 }, kMostBend[3] = { 88, 105, 70 }, kThumb[4] = { 0.0150f, 0.0122f, 0.0110f, 0.0088f };
static V3 BoneWay(int f, int b, float turned, bool knob)
{
    const float a = turned * kPi / 180, l = kBone[f][b];
    return { -kKnuckle[f][0] * (knob ? 0.24f : 0.10f) * l / 0.043f, -std::sin(a) * l, -std::cos(a) * l };
}
// The thumb's root, knuckle, joint and end: hooked (1) round the rim's inside, or lying along its near face (0); lift: off that
// face, its end the most (metres). rim: the wheel's radius there, whose bend it goes with (0: straight). From the knuckle to
// the tip 57 mm, as a man's
static V3 ThumbAt(int k, float hooked, float lift, float rim, float in)
{
    const V3 shut[4] = { { 0.020f, 0.003f + in, 0.080f }, { 0.0405f, -0.0045f + in, 0.0430f }, { 0.0560f, -0.0200f, 0.0275f + in }, { 0.0625f, -0.0265f - in, 0.0095f } };
    const V3 wide[4] = { { 0.020f, 0.003f + in, 0.080f }, { 0.0415f, -0.0030f + in, 0.0440f }, { 0.0660f, -0.0105f, 0.0335f + in }, { 0.0835f, -0.0145f - in, 0.0245f } };
    static const float up[4] = { 0.0f, 0.30f, 0.80f, 1.0f };
    V3 p = Mix(wide[k], shut[k], hooked) + V3{ 0, 0, lift * up[k] };
    if (rim > 0 && k)
        p.y -= p.x * p.x / (2 * rim);
    return p;
}
// How a hand's fingers lie on the wheel it holds: each joint's bend (degrees), the thumb's two ways and the wheel's radius (ThumbAt)
struct Curl { float bend[4][3] = {}; float thumb = 1, lift = 0, rim = 0; };
constexpr V3 kWrist{ 0, 0.012f, kPalm };
// Where a hand's joints are: each finger's from its knuckle to its tip, the thumb's; how far its palm is moved out (y)
struct HandPose { V3 finger[4][4], thumb[4]; float out = 0; V3 arm{ 0, 0, 1 }; }; // (arm: the forearm's way from the wrist)
static HandPose PoseOf(const Curl& c)
{
    HandPose h;
    for (int f = 0; f < 4; f++)
    {
        h.finger[f][0] = { kKnuckle[f][0], kKnuckle[f][1], kKnuckle[f][2] };
        float turned = 0;
        for (int b = 0; b < 3; b++)
            turned += c.bend[f][b], h.finger[f][b + 1] = h.finger[f][b] + BoneWay(f, b, turned, false);
    }
    for (int k = 0; k < 4; k++)
        h.thumb[k] = ThumbAt(k, c.thumb, c.lift, c.rim, 0);
    return h;
}
// Round something `round` thick (half), each bone turned until it lies on it. closed 0: about to take hold
static HandPose PoseRound(float round, float closed)
{
    HandPose h;
    const float in = round - kRimHalf; // (a thicker thing: everything further from its middle)
    const bool knob = in > 0;
    h.out = in;
    for (int f = 0; f < 4; f++)
    {
        h.finger[f][0] = { kKnuckle[f][0], kKnuckle[f][1] + in, kKnuckle[f][2] };
        float turned = 0;
        for (int b = 0; b < 3; b++)
        {
            const float y = h.finger[f][b].y, z = h.finger[f][b].z, d = std::sqrt(y * y + z * z), r = round + kThick[f] * (0.93f - 0.07f * float(b));
            float on = std::atan2(y, z) * 180 / kPi; // the way to the middle, and from it the way that only just touches
            while (on < turned - 90)
                on += 360;
            on -= std::asin(std::min(r / std::max(d, 1e-4f), 1.0f)) * 180 / kPi;
            turned += kLoose[b] + (std::clamp(on - turned, 0.0f, kMostBend[b]) - kLoose[b]) * closed;
            h.finger[f][b + 1] = h.finger[f][b] + BoneWay(f, b, turned, knob);
        }
    }
    const V3 ball[4] = { { 0.020f, 0.003f + in, 0.080f }, { 0.0380f, -0.0045f + in, 0.0430f }, { 0.0395f, -0.0200f, 0.0205f }, { 0.0330f, -0.0262f, 0.0015f } }; // (down a knob's side)
    for (int k = 0; k < 4; k++)
        h.thumb[k] = knob ? Mix(ThumbAt(k, 0, 0, 0, in), ball[k], closed) : ThumbAt(k, closed, 0, 0, in);
    return h;
}
static HandPose Mix(const HandPose& a, const HandPose& b, float t)
{
    HandPose h;
    for (int f = 0; f < 4; f++)
        for (int k = 0; k < 4; k++)
            h.finger[f][k] = Mix(a.finger[f][k], b.finger[f][k], t);
    for (int k = 0; k < 4; k++)
        h.thumb[k] = Mix(a.thumb[k], b.thumb[k], t);
    h.out = Mix(a.out, b.out, t), h.arm = Unit(Mix(a.arm, b.arm, t));
    return h;
}
static float Apart(const HandPose& a, const HandPose& b) // the most any joint has moved
{
    float most = std::max(std::fabs(a.out - b.out), Length(a.arm - b.arm) * 0.02f);
    for (int k = 0; k < 4; k++)
    {
        most = std::max(most, Length(a.thumb[k] - b.thumb[k]));
        for (int f = 0; f < 4; f++)
            most = std::max(most, Length(a.finger[f][k] - b.finger[f][k]));
    }
    return most;
}

// The hand as sculpted, half closed and its fingers apart; which bones each point goes with (0 the palm, 1 to 12 the fingers', 13
// to 15 the thumb's, 16 the forearm); its triangles by what they are of: the back, the inside, and the panel on the back
struct Hand3D
{
    struct Bound { uint8_t bone[3]; float share[3]; };
    Mesh m;
    std::vector<Bound> bound;
    std::vector<uint16_t> order[3];
    HandPose rest;
};
static Hand3D MakeHand3D()
{
    Hand3D h;
    HandPose& r = h.rest;
    const float spread[4] = { -0.17f, -0.055f, 0.055f, 0.17f };
    for (int f = 0; f < 4; f++)
    {
        r.finger[f][0] = { kKnuckle[f][0], kKnuckle[f][1], kKnuckle[f][2] };
        float turned = 0;
        for (int b = 0; b < 3; b++)
        {
            static const float bend[3] = { 34, 50, 30 };
            turned += bend[b];
            const float a = turned * kPi / 180;
            r.finger[f][b + 1] = r.finger[f][b] + V3{ spread[f] * kBone[f][b], -std::sin(a) * kBone[f][b], -std::cos(a) * kBone[f][b] };
        }
    }
    for (int k = 0; k < 4; k++)
        r.thumb[k] = ThumbAt(k, 0.35f, 0.010f, 0, 0);
    const V3 carpus[4] = { { -0.0165f, 0.0115f, 0.090f }, { -0.0060f, 0.0140f, 0.092f }, { 0.0050f, 0.0145f, 0.092f }, { 0.0150f, 0.0125f, 0.090f } };
    const auto finger = [&](int f, V3 p) {
        const V3* j = r.finger[f];
        const float t = kThick[f];
        const V3 x{ 1, 0, 0 };
        float d = 1;
        for (int b = 0; b < 3; b++)
        {
            static const float wide[4] = { 1.08f, 0.98f, 0.91f, 0.80f };
            const V3 end = b == 2 ? j[3] - Unit(j[3] - j[2]) * (t * 0.75f) : j[b + 1], way = Unit(end - j[b]), pad = Unit(Cross(way, x)); // (pad: the way its inside is)
            d = Joined(d, ToBone(p, j[b], end, t * wide[b], t * wide[b + 1]), b ? 0.0060f : 1e-6f);
            // the flesh between two joints, on the inside
            d = Joined(d, ToBone(p, Mix(j[b], end, 0.32f) + pad * (t * 0.20f), Mix(j[b], end, 0.72f) + pad * (t * 0.20f), t * wide[b] * 0.93f, t * wide[b + 1] * 0.94f), 0.005f);
        }
        // its two joints, a little wider than the bones
        d = Joined(d, ToBone(p, j[1] - x * (t * 0.12f), j[1] + x * (t * 0.12f), t * 0.95f, t * 0.95f), 0.005f);
        return Joined(d, ToBone(p, j[2] - x * (t * 0.09f), j[2] + x * (t * 0.09f), t * 0.87f, t * 0.87f), 0.005f);
    };
    const auto palm = [&](V3 p) {
        float d = 1;
        for (int f = 0; f < 4; f++)
            d = Joined(d, ToBone(p, carpus[f], r.finger[f][0] + V3{ 0, -0.0015f, 0.004f }, 0.0140f, kThick[f] * 1.14f), 0.011f);
        d = Joined(d, ToBone(p, { -0.004f, 0.010f, 0.070f }, { 0.004f, 0.016f, 0.026f }, 0.0145f, 0.0125f), 0.014f);
        d = Joined(d, ToBone(p, { -0.022f, 0.006f, 0.082f }, { -0.028f, 0.012f, 0.034f }, 0.0125f, 0.0120f), 0.010f); // the edge below the little finger
        d = Joined(d, ToBone(p, { 0.016f, 0.004f, 0.084f }, { 0.031f, 0.001f, 0.052f }, 0.0135f, 0.0145f), 0.012f);   // the ball of the thumb
        for (const float s : { -1.0f, 1.0f })
            d = Joined(d, ToBone(p, { s * 0.0105f, 0.0115f, 0.094f }, { s * 0.0110f, 0.0110f, 0.135f }, 0.0195f, 0.0205f), 0.012f); // the wrist
        return d;
    };
    const auto thumb = [&](V3 p) {
        float d = ToBone(p, r.thumb[0], r.thumb[1], kThumb[0] * 0.94f, kThumb[1] * 1.10f);
        d = Joined(d, ToBone(p, r.thumb[1], r.thumb[2], kThumb[1] * 0.98f, kThumb[2] * 1.02f), 0.006f);
        const V3 end = r.thumb[3] - Unit(r.thumb[3] - r.thumb[2]) * 0.0045f;
        d = Joined(d, ToBone(p, r.thumb[2], end, kThumb[2] * 1.02f, kThumb[3] * 1.04f), 0.004f);
        const V3 pad = Unit(V3{ -0.2f, -r.thumb[2].y - 0.030f, -r.thumb[2].z - 0.01f });
        return Joined(d, ToBone(p, Mix(r.thumb[2], end, 0.55f) + pad * 0.0022f, end + pad * 0.0010f, kThumb[2] * 0.92f, kThumb[3] * 0.95f), 0.005f);
    };
    const auto whole = [&](V3 p) {
        const float inPalm = palm(p);
        float d = Joined(inPalm, thumb(p), 0.0175f);
        // the web to the first finger
        d = Joined(d, ToBone(p, { 0.0375f, 0.006f, 0.036f }, { 0.0335f, 0.020f, 0.014f }, 0.0080f, 0.0090f), 0.012f);
        for (int f = 0; f < 4; f++)
            d = std::min(d, Joined(inPalm, finger(f, p), 0.0075f));
        // the glove's own folds: across the wrist, and at the root of the thumb
        const float wrist = Ramp(0.066f, 0.090f, p.z);
        if (wrist > 0 && std::fabs(d) < 0.01f)
            d += wrist * 0.0010f * std::pow(1 - std::fabs(std::sin(p.z * 330 + 1.3f * Grain(p.x * 45, p.y * 45, p.z * 30))), 2.0f);
        return d;
    };
    h.m = Sculpted(whole, { -0.056f, -0.062f, -0.066f }, { 0.100f, 0.052f, 0.128f }, 0.0034f);

    // what each point goes with, and which side of the hand it is on (inside above 0, about in metres)
    std::vector<float> inside(h.m.v.size()), panel(h.m.v.size());
    const auto nearest = [&](V3 p, float (&far2)[6]) { // 0 the palm, 1..4 the fingers, 5 the thumb
        far2[0] = palm(p), far2[5] = thumb(p);
        for (int f = 0; f < 4; f++)
            far2[f + 1] = finger(f, p);
    };
    const auto look = [&](size_t k) {
        const V3 p = h.m.v[k].p;
        float d[6], sum = 0, in = 0;
        nearest(p, d);
        const float least = *std::min_element(d, d + 6);
        for (int part = 0; part < 6; part++)
        {
            const float w = std::exp(-(d[part] - least) / 0.0035f);
            float side;
            if (part == 0)
                side = Mix(0.0265f, 0.0100f, Ramp(0.0f, 0.085f, p.z)) - 0.004f - p.y - 0.006f * Ramp(0.012f, 0.040f, p.x);
            else
            {
                const V3* j = part == 5 ? r.thumb : r.finger[part - 1];
                float best = 1e9f;
                side = 0;
                for (int b = part == 5 ? 1 : 0; b < 3; b++)
                {
                    const V3 way = j[b + 1] - j[b];
                    const float t = std::clamp(Dot(p - j[b], way) / Dot(way, way), 0.0f, 1.0f);
                    const V3 off = p - (j[b] + way * t), pad = part == 5 ? Unit(Cross(way, Cross({ -0.45f, -0.55f, -0.70f }, way))) : Unit(Cross(way, { 1, 0, 0 }));
                    if (const float l = Dot(off, off); l < best)
                        best = l, side = Dot(off, pad) - 0.0012f;
                }
            }
            in += side * w, sum += w;
        }
        inside.resize(h.m.v.size()), panel.resize(h.m.v.size());
        inside[k] = in / sum;
        // the panel: a shield on the back, from the knuckles to the wrist
        const float half = Mix(0.0285f, 0.0170f, Ramp(0.015f, 0.074f, p.z)), qx = std::fabs(p.x + 0.0010f) - half + 0.008f, qz = std::fabs(p.z - 0.0430f) - 0.0290f + 0.008f;
        const float box = std::sqrt(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qz, 0.0f) * std::max(qz, 0.0f)) + std::min(std::max(qx, qz), 0.0f) - 0.008f;
        panel[k] = inside[k] > -0.004f ? 0.02f : -box; // (above 0: on it)
        if (inside[k] > -0.004f)
            panel[k] = -0.02f;
    };
    for (size_t k = 0; k < h.m.v.size(); k++)
        look(k);
    // the seams: cut to a line, with a groove each side of it
    constexpr float kSeam = 0.0010f;
    for (const float level : { -kSeam, 0.0f, kSeam })
        Cut(h.m, inside, level, &panel);
    for (const float level : { -kSeam, 0.0f, kSeam })
        Cut(h.m, panel, level, &inside);
    for (size_t k = 0; k < h.m.v.size(); k++)
    {
        const float a = inside[k] / kSeam, b = panel[k] / kSeam;
        h.m.v[k].n = h.m.v[k].n * ((1 - 0.50f * std::exp(-a * a * 1.5f)) * (1 - 0.50f * std::exp(-b * b * 1.5f)));
    }
    for (size_t t = 0; t + 2 < h.m.i.size(); t += 3)
    {
        float in = 0, on = 0;
        for (int k = 0; k < 3; k++)
            in += inside[h.m.i[t + k]], on += panel[h.m.i[t + k]];
        auto& to = h.order[in > 0 ? 1 : on > 0 ? 2 : 0];
        to.insert(to.end(), h.m.i.begin() + ptrdiff_t(t), h.m.i.begin() + ptrdiff_t(t) + 3);
    }
    // the bones each point goes with
    for (const Vertex& v : h.m.v)
    {
        float d[6];
        nearest(v.p, d);
        const int f = int(std::min_element(d + 1, d + 6) - (d + 1)); // 0..3 a finger, 4 the thumb
        const V3* j = f == 4 ? r.thumb : r.finger[f];
        float past[3]; // how far past each bone's root
        for (int b = 0; b < 3; b++)
        {
            const V3 way = Unit(j[b + 1] - j[b]), before = b ? Unit(j[b] - j[b - 1]) : way;
            past[b] = Dot(v.p - j[b], Unit(way + before));
        }
        const float give = f == 4 ? 0.011f : 0.0075f;
        float s[4] = { 1, 0, 0, 0 };
        for (int b = 0; b < 3; b++)
        {
            const float over = (b == 0 ? (f == 4 ? Ramp(-0.004f, 0.034f, past[0]) * Ramp(0.012f, -0.004f, d[5] - d[0] * 0) : Ramp(-0.012f, 0.010f, past[0])) : Ramp(-give, give, past[b]));
            s[b + 1] = s[b] * over, s[b] -= s[b + 1];
        }
        if (const float arm = Ramp(-0.016f, 0.018f, v.p.z - kWrist.z); arm > 0)
        {
            h.bound.push_back({ { 0, 16, 0 }, { 1 - arm, arm, 0 } });
            continue;
        }
        Hand3D::Bound w{ { 0, 0, 0 }, { 0, 0, 0 } };
        int many = 0;
        float sum = 0;
        for (int b = 0; b < 4; b++)
            if (s[b] > 0.004f && many < 3)
                w.bone[many] = uint8_t(b ? 1 + f * 3 + b - 1 : 0), w.share[many] = s[b], sum += s[b], many++;
        for (float& q : w.share)
            q /= sum;
        h.bound.push_back(w);
    }
    return h;
}
// The hand's points with its joints there, as the meshes have them (40 bytes each). side -1: a right hand
static void BendHand(const Hand3D& h, const HandPose& now, float side, uint8_t* out)
{
    struct Move { V3 x, y, z, o; } move[17];
    const auto turn = [](V3 a, V3 b, V3 from, V3 to) { // the least turn that takes the way a to the way b, about `from`, brought to `to`
        const V3 v = Cross(a, b);
        const float c = Dot(a, b), k = 1 / std::max(1 + c, 1e-3f);
        Move m;
        m.x = { c + v.x * v.x * k, v.z + v.x * v.y * k, -v.y + v.x * v.z * k };
        m.y = { -v.z + v.x * v.y * k, c + v.y * v.y * k, v.x + v.y * v.z * k };
        m.z = { v.y + v.x * v.z * k, -v.x + v.y * v.z * k, c + v.z * v.z * k };
        m.o = to - (m.x * from.x + m.y * from.y + m.z * from.z);
        return m;
    };
    move[0] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, now.out, 0 } };
    move[16] = turn({ 0, 0, 1 }, now.arm, kWrist, kWrist + V3{ 0, now.out, 0 });
    for (int f = 0; f < 5; f++)
        for (int b = 0; b < 3; b++)
        {
            const V3 *a = f == 4 ? h.rest.thumb : h.rest.finger[f], *c = f == 4 ? now.thumb : now.finger[f];
            move[1 + f * 3 + b] = turn(Unit(a[b + 1] - a[b]), Unit(c[b + 1] - c[b]), a[b], c[b]);
        }
    for (size_t i = 0; i < h.m.v.size(); i++, out += 40)
    {
        const V3 p = h.m.v[i].p, n = h.m.v[i].n;
        V3 q, m;
        for (int k = 0; k < 3; k++)
        {
            if (h.bound[i].share[k] <= 0)
                continue;
            const Move& b = move[h.bound[i].bone[k]];
            const float s = h.bound[i].share[k];
            q = q + (b.x * p.x + b.y * p.y + b.z * p.z + b.o) * s, m = m + (b.x * n.x + b.y * n.y + b.z * n.z) * s;
        }
        const float w[10] = { q.x * side, q.y, q.z, 0, 0, 1, m.x * side, m.y, m.z, 0 };
        std::memcpy(out, w, 40);
    }
}

// --- a sleeve or a trouser leg, round the two bones of a limb
constexpr int kAlong = 47, kAround = 26, kHalf = kAlong / 2 + 1, kDome = 6; // (its joint is at the middle row; kHalf: the rows of each half)
struct Cloth
{
    float wide[kAlong];           // how thick it is (half), from its root to its end
    float fold[kAlong][kAround];  // its folds: in (metres)
    float shade[kAlong][kAround]; // and how dark they are
    float elbow;                  // how far out the joint is, bent
};
// wide: at the root, the middle of the upper bone, above the joint, below it, at the thickest below, the end. deep: the folds'
static Cloth MakeCloth(float upper, float lower, const float (&wide)[6], float deep, float elbow, float seed)
{
    Cloth c;
    c.elbow = elbow;
    const float at[6] = { 0, upper * 0.5f, upper - 0.03f, upper + 0.03f, upper + lower * 0.30f, upper + lower };
    for (int k = 0; k < kAlong; k++)
    {
        const float s = float(k) / (kAlong - 1), l = s < 0.5f ? s * 2 * upper : upper + (s * 2 - 1) * lower;
        int q = 0;
        while (q < 4 && l > at[q + 1])
            q++;
        c.wide[k] = Mix(wide[q], wide[q + 1], Ramp(at[q], at[q + 1], l));
        for (int j = 0; j < kAround; j++)
        {
            const float a = 2 * kPi * float(j) / kAround, x = std::cos(a), y = std::sin(a);
            // creases that run round and along it, closer together by the joint and where the end pushes it up
            const float at2 = s - 0.5f, tight = std::exp(-at2 * at2 / 0.012f), end = Ramp(0.80f, 0.97f, s);
            const float warp = Grain(x * 1.1f + seed, y * 1.1f, s * 5) * 1.0f + Grain(x * 2.3f, y * 2.3f + seed, s * 11) * 0.45f;
            const float ridge = std::pow(1 - std::fabs(std::sin(kPi * (s * 6.5f + warp * 1.25f + x * 0.35f))), 2.2f);
            const float across = std::pow(1 - std::fabs(std::sin(kPi * (s * 24 + warp * 1.1f))), 2.5f);
            const float amount = 0.40f + 0.50f * tight + 0.15f * Grain(x * 1.7f, y * 1.7f, s * 4 + seed);
            const float in = ridge * amount + across * (0.45f * end + 0.12f * tight);
            c.fold[k][j] = deep * (in - 0.30f - 0.9f * Grain(x * 1.3f, y * 1.3f + seed * 3, s * 7));
            c.shade[k][j] = std::clamp(1.03f - 0.60f * in, 0.40f, 1.0f);
        }
    }
    return c;
}
// The way of a bone's own space: its cloth's weave is fixed to that
struct Frame { V3 o, x, y, z; };
// Round the bones from `root` over `joint` to `end`: the points as the meshes have them, 2 * kHalf rows, each half in its own bone's
// space. sideA, sideB: which way its first column is, at the root and at the end
static void LayCloth(const Cloth& c, V3 root, V3 joint, V3 end, V3 sideA, V3 sideB, Frame (&own)[2], uint8_t* out)
{
    static float turn[kAround][2] = {};
    if (turn[0][0] == 0)
        for (int j = 0; j < kAround; j++)
            turn[j][0] = std::cos(2 * kPi * float(j) / kAround), turn[j][1] = std::sin(2 * kPi * float(j) / kAround);
    const V3 u = joint - root, l = end - joint;
    const float lu = Length(u), ll = Length(l), round = std::min({ 0.075f, lu * 0.45f, ll * 0.45f });
    const V3 du = u * (1 / lu), dl = l * (1 / ll), out2 = Unit(du - dl); // (out2: where the joint's point is)
    const float bent = std::clamp(1 - Dot(du, dl), 0.0f, 1.6f);
    static V3 p[kAlong][kAround];
    for (int k = 0; k < kAlong; k++)
    {
        const float s = float(k) / (kAlong - 1), d = s < 0.5f ? (s * 2 - 1) * lu : (s * 2 - 1) * ll; // (from the joint)
        V3 at, way;
        if (d < -round)
            at = joint + du * d, way = du;
        else if (d > round)
            at = joint + dl * d, way = dl;
        else // (round the corner)
        {
            const float t = (d + round) / (2 * round);
            at = joint + du * (-round * (1 - t) * (1 - t)) + dl * (round * t * t), way = Unit(du * (1 - t) + dl * t);
        }
        const V3 want = Mix(sideA, sideB, Ramp(0.15f, 0.98f, s)), side = Unit(want - way * Dot(want, way)), up = Cross(way, side);
        const float near2 = std::exp(-d * d / 0.0040f), w = c.wide[k];
        // its root is closed and round, a shoulder's end: where the wheel is far off, he sits forward and sees it
        const float dome = k < kDome ? std::max(0.02f, std::sin(0.5f * kPi * float(k) / kDome)) : 1.0f;
        if (k < kDome)
            at = root + du * (lu * 2 * float(kDome) / (kAlong - 1) - w * 0.85f * std::sqrt(1 - dome * dome));
        for (int j = 0; j < kAround; j++)
        {
            const V3 dir = side * turn[j][0] + up * turn[j][1];
            const float to = Dot(dir, out2);
            float r = w - c.fold[k][j];
            r += near2 * bent * (std::max(to, 0.0f) * c.elbow - std::max(-to, 0.0f) * 0.004f * (1 + 1.6f * std::cos(d * 260)));
            p[k][j] = at + dir * (r * dome);
        }
    }
    for (int half = 0; half < 2; half++)
    {
        Frame& f = own[half];
        const V3 way = half ? dl : du, want = half ? sideB : sideA;
        f.o = half ? joint : root, f.y = way, f.x = Unit(want - way * Dot(want, way)), f.z = Cross(f.x, f.y);
        for (int k = half * (kHalf - 1); k < kHalf + half * (kHalf - 1); k++)
            for (int j = 0; j < kAround; j++, out += 40)
            {
                const V3 round2 = p[k][(j + 1) % kAround] - p[k][(j + kAround - 1) % kAround], along = p[std::min(k + 1, kAlong - 1)][j] - p[std::max(k - 1, 0)][j];
                V3 n = Cross(along, round2);
                n = n * (-c.shade[k][j] / std::max(Length(n), 1e-9f));
                const V3 q = p[k][j] - f.o;
                const float w[10] = { Dot(q, f.x), Dot(q, f.y), Dot(q, f.z), 0, 0, 1, Dot(n, f.x), Dot(n, f.y), Dot(n, f.z), 0 };
                std::memcpy(out, w, 40);
            }
    }
}
// The triangles of either half: the stripe down its first column's side, or the rest
static std::vector<uint16_t> ClothOrder(bool stripe)
{
    std::vector<uint16_t> i;
    for (int k = 0; k + 1 < kHalf; k++)
        for (int j = 0; j < kAround; j++)
            if ((j == 0 || j == kAround - 1) == stripe)
            {
                const int a = k * kAround + j, b = k * kAround + (j + 1) % kAround, c = a + kAround, d = b + kAround;
                for (const int q : { a, b, c, b, d, c })
                    i.push_back(uint16_t(q));
            }
    return i;
}

// --- what does not bend: a boot, the trunk, cuffs
struct Shape3D { Mesh m; std::vector<uint16_t> other; }; // other: what is of a second colour
static Shape3D Sorted(Mesh m, std::vector<float> g) // (above 0: the second colour)
{
    Cut(m, g, 0);
    Shape3D s;
    std::vector<uint16_t> one;
    for (size_t t = 0; t + 2 < m.i.size(); t += 3)
    {
        auto& to = g[m.i[t]] + g[m.i[t + 1]] + g[m.i[t + 2]] > 0 ? s.other : one;
        to.insert(to.end(), m.i.begin() + ptrdiff_t(t), m.i.begin() + ptrdiff_t(t) + 3);
    }
    m.i = std::move(one), s.m = std::move(m);
    return s;
}
// A racing boot, its heel's bottom end at 0, the toe at -z, 28 cm long; other: its sole
constexpr float kBall = 0.190f; // from the heel to the ball of the foot
constexpr V3 kAnkle{ 0, 0.088f, -0.052f };
static Shape3D Boot()
{
    const auto f = [](V3 p) {
        float d = ToBone(p, { 0, 0.036f, -0.034f }, { 0, 0.040f, -0.070f }, 0.0330f, 0.0340f); // the heel
        d = Joined(d, ToBone(p, { 0, 0.056f, -0.078f }, { 0.002f, 0.034f, -0.170f }, 0.0340f, 0.0285f), 0.030f); // the instep
        for (const float s : { -1.0f, 1.0f })
            d = Joined(d, ToBone(p, { s * 0.010f + 0.002f, 0.026f, -0.150f }, { s * 0.016f + 0.004f, 0.022f, -0.200f }, 0.0255f, 0.0225f), 0.014f); // the ball
        d = Joined(d, ToBone(p, { -0.014f, 0.021f, -0.200f }, { -0.004f, 0.019f, -0.244f }, 0.0235f, 0.0200f), 0.022f), d = Joined(d, ToBone(p, { 0.018f, 0.021f, -0.200f }, { 0.008f, 0.019f, -0.246f }, 0.0225f, 0.0200f), 0.022f); // the toes
        d = Joined(d, ToBone(p, { 0, 0.060f, -0.050f }, { 0, 0.190f, -0.036f }, 0.0345f, 0.0440f), 0.030f); // the ankle
        // laces' folds over the instep; flat underneath, the sole standing out a little
        if (std::fabs(d) < 0.01f && p.y > 0.03f)
            d += 0.0011f * std::pow(1 - std::fabs(std::sin((p.z * 0.8f - p.y * 0.6f) * 300)), 2.0f) * Ramp(-0.185f, -0.165f, p.z) * Ramp(-0.050f, -0.075f, p.z) * Ramp(0.030f, 0.018f, std::fabs(p.x));
        d -= 0.0016f * Ramp(0.0165f, 0.0150f, p.y);
        return std::max(d, 0.0f - p.y);
    };
    Mesh m = Sculpted(f, { -0.062f, -0.006f, -0.285f }, { 0.066f, 0.150f, 0.012f }, 0.0050f, 0.8f);
    std::vector<float> g;
    for (const Vertex& v : m.v)
        g.push_back(0.0157f - v.p.y);
    return Sorted(std::move(m), std::move(g));
}
// The trunk from the hips (0) up to the neck, its back to +z; other: the belt round it
constexpr float kTrunk = 0.455f; // to the shoulders' height
static Shape3D Trunk()
{
    const auto f = [](V3 p) {
        const V3 q{ std::fabs(p.x), p.y, p.z };
        float d = ToBone(q, { 0, 0.02f, 0.00f }, { 0.085f, 0.00f, 0.00f }, 0.100f, 0.092f);          // the hips
        d = Joined(d, ToBone(q, { 0, 0.14f, -0.005f }, { 0.055f, 0.15f, 0.00f }, 0.108f, 0.098f), 0.06f); // the waist
        d = Joined(d, ToBone(q, { 0.045f, 0.24f, 0.00f }, { 0.075f, 0.38f, 0.00f }, 0.112f, 0.108f), 0.06f); // the chest
        d = Joined(d, ToBone(q, { 0.04f, 0.475f, 0.030f }, { 0.165f, 0.455f, 0.020f }, 0.055f, 0.056f), 0.07f); // the shoulders
        d = Joined(d, ToBone(p, { 0, 0.455f, 0.035f }, { 0, 0.500f, 0.028f }, 0.066f, 0.058f), 0.05f);         // the neck's root
        if (std::fabs(d) < 0.03f)
            d += 0.0050f * std::sin(p.y * 62 + 1.9f * Grain(p.x * 7, p.y * 5, p.z * 7)) * (0.6f + 0.4f * Grain(p.x * 11 + 5, p.y * 9, p.z * 11)) * Ramp(0.44f, 0.25f, p.y);
        return d;
    };
    Mesh m = Sculpted(f, { -0.245f, -0.12f, -0.150f }, { 0.245f, 0.62f, 0.150f }, 0.0125f, 0.7f);
    std::vector<float> g;
    for (const Vertex& v : m.v)
        g.push_back(0.021f - std::fabs(v.p.y - 0.085f - 0.05f * std::fabs(v.p.x)));
    return Sorted(std::move(m), std::move(g));
}
// A skin over sections, each a ring round y at a height, half as wide as `w` and as deep as `h`; ribs: that many, `deep`
struct Ring { float y, w, h; };
static Mesh Turned(const std::vector<Ring>& line, int around, int ribs = 0, float deep = 0)
{
    Mesh m;
    const int rings = int(line.size());
    for (const Ring& r : line)
        for (int c = 0; c < around; c++)
        {
            const float a = 2 * kPi * float(c) / float(around), out = ribs ? deep * std::cos(a * float(ribs)) : 0;
            m.v.push_back({ { std::cos(a) * (r.w + out), r.y, std::sin(a) * (r.h + out) }, 0, 0, {} });
        }
    for (int k = 0; k + 1 < rings; k++)
        for (int c = 0; c < around; c++)
        {
            const int q[4] = { k * around + c, k * around + (c + 1) % around, (k + 1) * around + c, (k + 1) * around + (c + 1) % around };
            for (const auto& t : { std::array{ q[0], q[2], q[1] }, std::array{ q[1], q[2], q[3] } })
            {
                Vertex &a = m.v[size_t(t[0])], &b = m.v[size_t(t[1])], &d = m.v[size_t(t[2])];
                const V3 n = Cross(b.p - a.p, d.p - a.p);
                a.n = a.n + n, b.n = b.n + n, d.n = d.n + n;
                for (const int i : t)
                    m.i.push_back(uint16_t(i));
            }
        }
    for (int k = 0; k < rings; k++)
        for (int c = 0; c < around; c++)
        {
            Vertex& v = m.v[size_t(k * around + c)];
            v.n = Unit(v.n) * (ribs ? 0.78f + 0.22f * std::cos(2 * kPi * float(c) / float(around) * float(ribs)) : 1.0f);
        }
    return m;
}
