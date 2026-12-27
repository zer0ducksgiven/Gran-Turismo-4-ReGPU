// How the driver changes gear and works the pedals in a closed car (included by cockpit_dash.cpp, before cockpit_arms.inl, which
// draws him doing it). GT4 says which gear is next the moment a change begins, and holds the clutch out for up to 0.7 s: long
// enough for a hand to go to the lever, take it through the gate and be back on the wheel. The pedals go as far as GT4's own
// throttle and brake do; the clutch is this driver's.

// The change of gear
struct Shift
{
    int gear = -2;              // where the lever is, or is being put; -1 out of gear
    float from[2] = {}, to[2] = {}; // across and forward in the gate, -1 to 1, before and after
    float pull = 0;             // a sequential one: back for the next gear up (-1), forward for the one down
    float t = 1;                // how far the lever is from the one to the other
    float hand = 0;             // the hand: 0 on the wheel, 1 on the knob
    float linger = 0;           // seconds it stays there after
    bool down = false;          // the last change was to a lower gear
    bool can = false;           // there is a lever for a hand to take
    const void* car = nullptr;
} g_shift;
// The feet: where they are and how far each pedal is down
struct Eased // led to where it should be, without a jerk
{
    float at = 0, speed = 0;
    float To(float want, float quick, float dt)
    {
        for (float t = 0; t < dt; t += 0.004f)
        {
            const float h = std::min(0.004f, dt - t);
            speed += (quick * quick * (want - at) - 2 * quick * speed) * h, at += speed * h;
        }
        return at;
    }
};
struct Feet { Eased pedal[3], left, right; } g_feet; // clutch, brake, throttle; left: 0 on its rest, 1 on the clutch; right: 0 on the throttle, 1 on the brake

static float Smooth(float t) { return t = std::clamp(t, 0.0f, 1.0f), t * t * t * (10 + t * (6 * t - 15)); } // (at rest at both ends, and no jolt there)
constexpr float kReach = 0.24f, kThrow = 0.17f, kLinger = 0.05f, kBack = 0.36f; // seconds: to the lever, through the gate, there, and back

// Where a gear is in the gate: 1, 3 and 5 forward
static void GateOf(int gear, float (&at)[2])
{
    const int n = std::clamp(gear, 0, 6);
    if (gear < 0) // (out of gear)
    {
        at[0] = at[1] = 0;
        return;
    }
    at[0] = n == 0 ? -1.0f : float((n - 1) / 2 - 1), at[1] = n == 0 || n % 2 ? 1.0f : -1.0f;
}
// Once a picture. driver: he is there to be seen (else the lever moves by itself). free: the hand for it may leave the wheel
static void StepShift(bool driver, bool free, float dt)
{
    Shift& s = g_shift;
    if (s.car != g_cabin.get() || s.gear < -1)
    {
        s = {}, s.car = g_cabin.get(), s.gear = g_gear;
        GateOf(s.gear, s.to), std::copy(s.to, s.to + 2, s.from);
        g_feet = {};
    }
    V3 foot;
    s.can = driver && g_cabin->knobHalf > 0 && LeverFoot(foot);
    const bool moving = s.t < 1;
    if (moving)
    {
        s.t = std::min(s.t + dt / (s.can ? kThrow : 0.26f), 1.0f);
        if (s.t >= 1)
            s.linger = kLinger;
    }
    else if (g_gear != s.gear && (!s.can || s.hand >= 1))
    {
        s.down = g_gear < s.gear, s.pull = s.down ? 1.0f : -1.0f;
        std::copy(s.to, s.to + 2, s.from), s.gear = g_gear, s.t = 0;
        GateOf(s.gear, s.to);
    }
    else
        s.linger = std::max(s.linger - dt, 0.0f);
    const bool wanted = s.can && (s.t < 1 || s.linger > 0 || g_gear != s.gear);
    if (wanted && (free || s.hand > 0))
        s.hand = std::min(s.hand + dt / kReach, 1.0f);
    else if (!wanted)
        s.hand = std::max(s.hand - dt / kBack, 0.0f);
}
// The lever's ways: out of the one gear, across, and into the next
static void LeverWays(V3& x, V3& y, V3& z)
{
    const Shift& s = g_shift;
    float a, b = 0;
    if (g_cabin->sequential)
        a = s.pull * std::sin(s.t * kPi) * 7.0f * kPi / 180;
    else
    {
        const bool same = s.from[0] == s.to[0]; // (straight through the middle)
        const float out = Smooth(s.t * (same ? 2.0f : 2.6f)), in = Smooth(same ? s.t * 2 - 1 : (s.t - 0.615f) / 0.385f), across = Smooth((s.t - 0.25f) / 0.5f);
        const float ahead = s.from[1] == s.to[1] && same ? s.to[1] : same ? s.from[1] + (s.to[1] - s.from[1]) * Smooth(s.t) : s.from[1] * (1 - out) + s.to[1] * in;
        a = ahead * 9.0f * kPi / 180, b = (s.from[0] + (s.to[0] - s.from[0]) * across) * 6.0f * kPi / 180;
    }
    y = Unit({ std::sin(b), std::cos(a) * std::cos(b), -std::sin(a) }), x = Unit(Cross(y, { 0, 0, 1 })), z = Cross(x, y);
}

// --- the pedals: each hangs from its arm's top, this much above its pad's middle and behind it
constexpr float kArmUp = 0.222f, kArmBack = -0.034f, kPedalMost[3] = { 15.0f, 6.5f, 11.0f }; // (degrees, right down)
static void StepPedals(bool racing, float dt)
{
    Feet& f = g_feet;
    const Shift& s = g_shift;
    static const bool test = std::getenv("GT4_FEET_TEST") != nullptr; // the brake and the throttle by turns, a second and a half each
    if (test)
    {
        const bool brake = GetTickCount64() / 1500 % 2;
        g_brake = brake ? 0.9f : 0.0f, g_throttle = brake ? 0.0f : 1.0f;
    }
    const bool clutch = g_cabin->pedals.clutch, still = racing && std::fabs(g_speed) < 3.0f && g_throttle < 0.25f;
    // the clutch goes down as the hand nears the lever, and comes up as it leaves; a sequential box needs it only on the way down
    const bool change = s.can && (g_gear != s.gear || s.t < 1) && !(g_cabin->sequential && (g_gear > s.gear || (s.t < 1 && !s.down)));
    if (clutch && racing && g_clutch >= 0) // the player's own foot (Rygar Edition's real gearboxes)
        f.left.To(g_clutch > 0.02f ? 1.0f : 0.0f, 30.0f, dt), f.pedal[0].To(g_clutch, 40.0f, dt);
    else
    {
        f.left.To(clutch && (change || still || f.pedal[0].at > 0.15f) ? 1.0f : 0.0f, change ? 26.0f : 11.0f, dt);
        f.pedal[0].To(clutch && (still || (change && f.left.at > 0.6f)) ? 1.0f : 0.0f, change ? 30.0f : 14.0f, dt);
    }
    f.pedal[1].To(racing ? g_brake : 0.0f, 20.0f, dt);
    f.pedal[2].To(racing ? g_throttle : 0.0f, 22.0f, dt);
    // the right foot goes over to the brake, and back when it is let go
    static float held = 0; // (it stays a moment: the brake is dabbed)
    held = g_brake > 0.02f && racing ? 0.12f : std::max(held - dt, 0.0f);
    f.right.To(held > 0 ? 1.0f : 0.0f, 20.0f, dt);
}
static int PedalOf(char which) { return which == 'c' ? 0 : which == 'b' ? 1 : 2; }
// A place on a pedal, given as it is untouched, where it is now
static V3 OnPedal(int k, V3 p)
{
    const float* at = g_cabin->pedals.at[k];
    const float a = std::clamp(g_feet.pedal[k].at, 0.0f, 1.0f) * kPedalMost[k] * kPi / 180, c = std::cos(a), s = std::sin(a);
    const float y0 = at[1] + kArmUp, z0 = at[2] + kArmBack, y = p.y - y0, z = p.z - z0;
    return { p.x, y0 + y * c - z * s, z0 + y * s + z * c };
}
static void PedalWays(float (&m)[3][4], char which)
{
    const V3 o = OnPedal(PedalOf(which), {}), x = OnPedal(PedalOf(which), { 1, 0, 0 }) - o, y = OnPedal(PedalOf(which), { 0, 1, 0 }) - o, z = OnPedal(PedalOf(which), { 0, 0, 1 }) - o;
    const float rows[3][4] = { { x.x, y.x, z.x, o.x }, { x.y, y.y, z.y, o.y }, { x.z, y.z, z.z, o.z } };
    std::memcpy(m, rows, sizeof rows);
}
