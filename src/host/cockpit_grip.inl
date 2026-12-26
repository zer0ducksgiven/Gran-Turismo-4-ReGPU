// A driver's hand: its shape, and how it lies on the wheel it holds (included by cockpit_dash.cpp before cockpit_arms.inl).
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
constexpr float kPalm = 0.094f, kRimHalf = 0.0155f; // from the rim's middle to the wrist; half the rim's thickness
struct HandShape { Mesh m; std::vector<uint16_t> inner; }; // inner: the palm's and the fingers' insides (m's points)
// A left hand's knuckles (the little finger's first), its fingers' bones and how thick they are; how far each joint is bent in an
// open hand, and the furthest it goes
static const float kKnuckle[4][3] = { { -0.0305f, 0.0235f, 0.0060f }, { -0.0105f, 0.0270f, -0.0010f }, { 0.0105f, 0.0285f, -0.0030f }, { 0.0310f, 0.0270f, 0.0000f } };
static const float kBone[4][3] = { { 0.034f, 0.021f, 0.018f }, { 0.043f, 0.027f, 0.021f }, { 0.046f, 0.030f, 0.021f }, { 0.043f, 0.026f, 0.020f } };
static const float kThick[4] = { 0.0088f, 0.0099f, 0.0104f, 0.0102f }, kLoose[3] = { 14, 24, 14 }, kMostBend[3] = { 88, 105, 70 }, kThumb[4] = { 0.0125f, 0.0122f, 0.0112f, 0.0092f };
static V3 BoneWay(int f, int b, float turned, bool knob)
{
    const float a = turned * kPi / 180, l = kBone[f][b];
    return { -kKnuckle[f][0] * (knob ? 0.24f : 0.10f) * l / 0.043f, -std::sin(a) * l, -std::cos(a) * l };
}
// The thumb's joints: hooked (1) round the rim's inside, or lying along its near face (0); lift: off that face, its end the most
// (metres). rim: the wheel's radius there, whose bend it goes with (0: straight)
static V3 ThumbAt(int k, float hooked, float lift, float rim, float in)
{
    const V3 shut[4] = { { 0.040f, -0.003f + in, 0.038f }, { 0.050f, -0.0145f, 0.0330f + in }, { 0.0590f, -0.0245f - in, 0.0170f }, { 0.0640f, -0.0265f - in, -0.0030f } };
    const V3 wide[4] = { { 0.040f, -0.002f + in, 0.038f }, { 0.056f, -0.0080f, 0.0360f + in }, { 0.0740f, -0.0130f - in, 0.0270f }, { 0.0880f, -0.0150f - in, 0.0130f } };
    static const float up[4] = { 0.0f, 0.45f, 0.85f, 1.0f };
    V3 p = wide[k] + (shut[k] - wide[k]) * hooked + V3{ 0, 0, lift * up[k] };
    if (rim > 0)
        p.y -= p.x * p.x / (2 * rim) * (k ? 1.0f : 0.5f);
    return p;
}

// How a hand's fingers lie on the wheel it holds: each joint's bend (degrees), the thumb's two ways and the wheel's radius (ThumbAt)
struct Curl { float bend[4][3] = {}; float thumb = 1, lift = 0, rim = 0; };
// Where a hand is in the wheel's own space: its middle and its ways there
struct Into
{
    V3 o, x, y, z;
    V3 operator()(V3 p) const { return o + x * p.x + y * p.y + z * p.z; }
};
// The hand laid on the very wheel there: each finger closes, joint after joint, until it lies on the rim, or on the back of a
// spoke that is in its way, and stays there; the thumb hooks round as far as it can, else lies along the rim or on the spoke.
// side: -1 for a right hand (its x the other way). Returns how poor a hold it is: 0 none of it in the way
static float Grasp(const grip::Field& wheel, const Into& into, float side, float rim, Curl& out)
{
    constexpr float kGive = 0.0010f; // (a glove's)
    const auto room = [&](V3 p, float r) { p.x *= side; const V3 q = into(p); return wheel.At(q.x, q.y, q.z) - r; };
    float poor = 0, all[4];
    const auto free = [&](int f, const float* bend) { // whether a finger bent so is clear
        V3 at{ kKnuckle[f][0], kKnuckle[f][1], kKnuckle[f][2] };
        float turned = 0;
        for (int b = 0; b < 3; b++)
        {
            turned += bend[b];
            const V3 way = BoneWay(f, b, turned, false);
            for (int k = b ? 1 : 3; k <= 6; k++)
                if (room(at + way * (float(k) / 6), kThick[f] * (1.02f - 0.08f * float(b))) < -2 * kGive)
                    return false;
            at = at + way;
        }
        return true;
    };
    for (int f = 0; f < 4; f++)
    {
        const V3 root{ kKnuckle[f][0], kKnuckle[f][1], kKnuckle[f][2] };
        const auto along = [&](int b, V3 from, float turned) { // the least room of a bone
            const V3 way = BoneWay(f, b, turned, false);
            const float r0 = kThick[f] * (b == 0 ? 1.05f : b == 1 ? 1.02f : 0.93f), r1 = kThick[f] * (b == 0 ? 1.02f : b == 1 ? 0.93f : 0.84f);
            float least = 1;
            const int n = b == 0 ? 7 : 5;
            for (int k = b == 0 ? 2 : 1; k <= n; k++) // (the knuckle is where it is)
            {
                const float t = float(k) / float(n) * (b == 2 ? 0.92f : 1.0f);
                least = std::min(least, room(from + way * t, r0 + (r1 - r0) * t));
            }
            return least;
        };
        float best = 1e9f;
        for (int open = 0; open < 6; open++) // (the first joints less, for the last to have room)
        {
            float bend[3], turned = 0, deep = 0;
            V3 at = root;
            for (int b = 0; b < 3; b++)
            {
                const float lo = b == 0 ? 0.0f : -22.0f, hi = b == 2 ? kMostBend[b] : kMostBend[b] * (1 - 0.17f * float(open));
                float good = lo, room0 = -1;
                bool found = false;
                for (float a = lo; a <= hi + 0.1f; a += 4)
                {
                    const float r = along(b, at, turned + a);
                    if (r >= -kGive)
                        good = a, found = true;
                    else if (found) // (in between: where it touches)
                    {
                        float in0 = good, in1 = a;
                        for (int k = 0; k < 4; k++)
                        {
                            const float m = (in0 + in1) / 2;
                            (along(b, at, turned + m) >= -kGive ? in0 : in1) = m;
                        }
                        good = in0;
                        break;
                    }
                    else if (r > room0 || a == lo)
                        room0 = r, good = a;
                }
                if (!found)
                    deep = std::max(deep, -room0);
                bend[b] = good, turned += good, at = at + BoneWay(f, b, turned, false);
            }
            const float cost = deep * 200 + float(open) * 0.08f;
            if (cost < best)
            {
                best = cost;
                std::copy(bend, bend + 3, out.bend[f]);
            }
            if (deep <= 0)
                break;
        }
        all[f] = out.bend[f][0] + out.bend[f][1] + out.bend[f][2];
        poor += best + std::clamp((170 - all[f]) / 170, 0.0f, 1.0f);
    }
    // a finger beside one that a spoke holds open does not stay shut: they go together
    for (const int f : { 0, 1, 2, 3, 2, 1, 0 })
    {
        const float beside = std::min(f > 0 ? all[f - 1] : 1e9f, f < 3 ? all[f + 1] : 1e9f), over = all[f] - beside - 38;
        if (over <= 0 || all[f] < 1)
            continue;
        poor += over * 0.015f;
        for (const float share : { 1.0f, 0.6f, 0.3f })
        {
            const float less = 1 - over * share / all[f], bend[3] = { out.bend[f][0] * (0.5f + 0.5f * less), out.bend[f][1] * less, out.bend[f][2] * less };
            if (free(f, bend))
            {
                std::copy(bend, bend + 3, out.bend[f]), all[f] = bend[0] + bend[1] + bend[2];
                break;
            }
        }
    }
    out.rim = rim;
    const auto thumb = [&](float hooked, float lift) {
        float least = 1;
        for (int k = 4; k <= 12; k++)
        {
            const int a = std::min(k / 4, 2);
            const float t = float(k - a * 4) / 4;
            const V3 p = ThumbAt(a, hooked, lift, rim, 0), q = ThumbAt(a + 1, hooked, lift, rim, 0);
            least = std::min(least, room(p + (q - p) * t, kThumb[a] + (kThumb[a + 1] - kThumb[a]) * t));
        }
        return least;
    };
    // hooked as far as it goes with its near bones on the rim; what is in its way it lies on, along the rim
    float lies = 1;
    for (const float hooked : { 1.0f, 0.75f, 0.5f, 0.25f, 0.0f })
    {
        float up = 0.032f;
        if (thumb(hooked, up) < -kGive)
            continue;
        while (up > -0.034f && thumb(hooked, up - 0.004f) >= -kGive)
            up -= 0.004f;
        for (float half = 0.002f; half > 0.0004f; half /= 2)
            if (thumb(hooked, up - half) >= -kGive)
                up -= half;
        if (up < lies - 0.003f)
            lies = up, out.thumb = hooked, out.lift = up;
        if (up < -0.004f)
            break;
    }
    if (lies == 1)
        out.thumb = 0, out.lift = 0.032f;
    return poor + std::max(out.lift, 0.0f) * 30 + (1 - out.thumb) * 0.25f + (lies == 1 ? 1.0f : 0.0f);
}

// A left hand about something round and long (the wheel's rim, a gear knob) whose middle is at 0 and which lies along x: the thumb's end
// is +x, z goes to the wrist, y out of the back of the hand. As a racing driver holds a wheel at a quarter to three: the palm's
// edge and the roots of the fingers on the rim's outside, the fingers round behind it, each bone laid against it, their tips
// just showing on its inside, and the thumb hooked over its near face, where the spoke is. closed 0: about to take hold.
// curl: its fingers and its thumb as Grasp has them, not by `closed`; like: a hand made before, whose soft shadows it takes
static HandShape MakeHand(float round, float closed, const Curl* curl = nullptr, const HandShape* like = nullptr)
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
    for (int f = 0; f < 4; f++)
    {
        V3 joint[4] = { { kKnuckle[f][0], kKnuckle[f][1] + in, kKnuckle[f][2] } };
        float turned = 0;
        for (int b = 0; b < 3; b++)
        {
            float bend;
            if (curl)
                bend = curl->bend[f][b];
            else
            {
                const float y = joint[b].y, z = joint[b].z, d = std::sqrt(y * y + z * z), r = round + kThick[f] * (0.93f - 0.07f * float(b));
                float on = std::atan2(y, z) * 180 / kPi; // the way to the middle, and from it the way that only just touches
                while (on < turned - 90)
                    on += 360;
                on -= std::asin(std::min(r / std::max(d, 1e-4f), 1.0f)) * 180 / kPi;
                bend = kLoose[b] + (std::clamp(on - turned, 0.0f, kMostBend[b]) - kLoose[b]) * closed;
            }
            turned += bend;
            joint[b + 1] = joint[b] + BoneWay(f, b, turned, knob);
        }
        // its middle line, the joints rounded, a little thicker at each
        std::vector<Ring> line{ { joint[0] + V3{ 0, -0.002f, 0.016f }, X, kThick[f] * 0.95f, kThick[f] * 0.95f } };
        const float wide[4] = { 1.05f, 1.02f, 0.93f, 0.84f };
        for (int b = 0; b < 4; b++)
            line.push_back({ joint[b] + (b == 3 ? Unit(joint[2] - joint[3]) * (kThick[f] * 0.8f) : V3{}), X, kThick[f] * wide[b], kThick[f] * wide[b] });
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
        const V3 ball[4] = { { 0.039f, -0.003f + in, 0.040f }, { 0.041f, -0.0120f, 0.0260f }, { 0.0365f, -0.0190f, 0.0060f }, { 0.0300f, -0.0230f, -0.0130f } }; // (down a knob's side)
        V3 at[4];
        if (knob)
            for (int k = 0; k < 4; k++)
                at[k] = ThumbAt(k, 0, 0, 0, in) + (ball[k] - ThumbAt(k, 0, 0, 0, in)) * closed;
        else
            for (int k = 0; k < 4; k++)
                at[k] = curl ? ThumbAt(k, curl->thumb, curl->lift, curl->rim, in) : ThumbAt(k, closed, 0, 0, in);
        std::vector<Ring> line;
        for (int k = 0; k < 4; k++)
            line.push_back({ at[k], X, kThumb[k], kThumb[k] * 0.94f });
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
    if (like && like->m.v.size() == h.m.v.size())
    {
        for (size_t k = 0; k < h.m.v.size(); k++)
            h.m.v[k].n = h.m.v[k].n * std::sqrt(Dot(like->m.v[k].n, like->m.v[k].n));
        return h;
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
