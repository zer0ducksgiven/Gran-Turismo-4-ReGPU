// How the driver's fingers close on the wheel he holds (included by cockpit_dash.cpp after cockpit_body.inl, which has the hand)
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
