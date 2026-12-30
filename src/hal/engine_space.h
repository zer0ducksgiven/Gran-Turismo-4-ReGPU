#pragma once
// Where the parts of the simulated engine's sound come from (engine_synth.cpp). GT4 plays all of a car from its middle. Here the
// exhaust and its bangs are at the ends of its pipes, the engine, its intake and the turbo where the engine sits, the gears
// between the two, and each goes by the picture's camera: its side, how far it is (which also gives the shift in pitch as a car
// goes by), and which end of the car faces the camera. Seen from behind, where a race is driven, it is as it was mixed, but for
// the engine and the turbo's whistle, which are brought up from under the exhaust (EngineLift). Then
// what the sound comes back from: the place about a loud car, and tunnels. 48 kHz.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hal
{
struct Spot
{
    float x = 0, y = 0, z = 0; // as the camera sees it, m: right, up, and behind it
    float Far() const { return std::sqrt(x * x + y * y + z * z); }
};
struct Where // the car, to the camera
{
    Spot exhaust{ 0, -1, -4 }, engine{ 0, -1, -7.4f }, gears{ 0, -1, -6 }, car{ 0, -1, -6 }, ahead{ 0, 0, -1 }; // (ahead: the way its nose points, 1 long)
};
enum Part { kFromExhaust, kFromEngine, kFromTurbo, kFromGears, kParts };

struct Aim { float loud = 1, left = 1, right = 1, dark = 0, far_ = 5, ears = 0, spread = 1; }; // dark: what the highs lose, 0..1; ears: how much sooner the right one has it, frames; spread: how wide of its middle it is

inline float Inside(const Where& w) { return std::clamp((4.2f - w.car.Far()) / 1.2f, 0.0f, 1.0f); } // the eye is in the car, or on it
// How much of a part's front is seen: 0 from behind the car, 1 from ahead of it
inline float Fronted(const Where& w, const Spot& p)
{
    const float d = std::max(p.Far(), 0.3f);
    return std::clamp(0.5f - 0.5f * (p.x * w.ahead.x + p.y * w.ahead.y + p.z * w.ahead.z) / d, 0.0f, 1.0f);
}
inline Aim AimOf(const Where& w, Part part)
{
    const Spot& p = part == kFromExhaust ? w.exhaust : part == kFromGears ? w.gears : w.engine;
    const float d = p.Far(), inside = Inside(w), front = Fronted(w, p);
    Aim a;
    // Each end is loudest from its own side
    float db = part == kFromExhaust ? -(4.5f - 3 * inside) * front - 2 * inside : part == kFromEngine ? std::min(8.0f, (8 - 5 * inside) * front + 4 * inside) : part == kFromTurbo ? std::min(3.0f, 3 * front + inside) : 0;
    db += (1 - inside) * std::clamp(20 * std::log10((w.car.Far() + 1.5f) / (d + 1.5f)), -4.0f, 4.0f);
    a.loud = std::pow(10.0f, db / 20);
    const float side = std::clamp(p.x / std::max(d, 2.5f), -1.0f, 1.0f), turn = (1 + 0.8f * side) * 0.785398f;
    a.left = 1.414214f * std::cos(turn), a.right = 1.414214f * std::sin(turn);
    a.ears = 13 * side;
    // What is behind one's head, and what comes round the car, has lost its edge
    a.dark = std::min(0.55f, 0.15f * std::clamp(p.z / std::max(d, 0.5f), 0.0f, 1.0f) + (part == kFromExhaust ? (0.4f - 0.3f * inside) * front : 0));
    a.far_ = std::min(d, 110.0f), a.spread = std::min(1.0f, 7 / std::max(d, 1.0f)); // (a far car is a point)
    return a;
}

// Some engines are 6 dB under their exhaust as they are made and some 20, and from behind the car the second kind was all exhaust. So
// one that is far under is brought up some, the same for every view; and from behind the car, where the exhaust is nearest and all of
// it is to be heard, the engine is brought up to a few dB under it. From beside it, and from in it, the place alone tells them apart.
// ratio: the engine's power to the exhaust's, as made. What to make it louder by, dB
inline float Behind(const Where& w) { return (1 - Inside(w)) * std::clamp(1 - 2 * Fronted(w, w.engine), 0.0f, 1.0f); }
// factory: it draws through a filter box, and from behind there is less of it to be heard
inline float EngineLift(const Where& w, float ratio, bool factory)
{
    const float is = 10 * std::log10(std::max(ratio, 1e-6f)), up = std::clamp(-12 - is, 0.0f, 10.0f);
    return up + Behind(w) * std::clamp((factory ? -8 : -6) - (is + up), 0.0f, 6.0f);
}
// How far behind the car's middle its engine sits, m
inline float EngineBack(const Where& w) { return -((w.engine.x - w.car.x) * w.ahead.x + (w.engine.y - w.car.y) * w.ahead.y + (w.engine.z - w.car.z) * w.ahead.z); }
inline void MoveEngine(Where& w, float back)
{
    const float by = EngineBack(w) - back;
    w.engine.x += by * w.ahead.x, w.engine.y += by * w.ahead.y, w.engine.z += by * w.ahead.z;
}
// The view from behind a car with its engine there. One in front is as Where has it; one amidships or behind is nearer the eye, and louder
inline Where FromBehind(float back)
{
    Where w;
    if (back > 0)
        w.engine.z = w.car.z + back;
    return w;
}
// How loud the engine and its intake are to be over the exhaust from behind the car, under power, dB. A silenced car is mostly its
// engine; an open pipe is heard over it. stage: the exhaust fitted, 0 as sold to 3 racing
inline float MotorGoal(int stage, bool open) { return open ? -3.0f : 6 - 3.0f * float(std::clamp(stage, 0, 3)); }
// What gets it there: one gain for each engine, found while it pulls near its top and then all but fixed, so that the balance still changes with
// the revs and the throttle. It comes after the car's loudness is settled, and what else is heard stays as loud as it was
class MotorGain
{
    static constexpr float kMost = 18, kLeast = -8, kSure = 10; // (dB; dB, with an open exhaust: a rear engine's intake is over it by itself; seconds)
    float db = 0, sure = 0;

public:
    // goal: MotorGoal. It is near its top for moments only, so the first guess is heard for long: about where cars with such a goal end up
    void Start(float goal) { db = 5 + 5 * std::clamp((goal + 3) / 9, 0.0f, 1.0f), sure = 0.5f; }
    // engine, exhaust: their power as made, the exhaust's also behind its silencer (muffled); back: how far the engine sits behind the car's
    // middle, m
    void Learn(float engine, float exhaust, float muffled, float goal, bool factory, float back, float seconds)
    {
        if (engine <= 1 || exhaust <= 1 || muffled <= 1)
            return;
        const Where w = FromBehind(back);
        const float place = 20 * std::log10(AimOf(w, kFromEngine).loud / AimOf(w, kFromExhaust).loud);
        const float is = 10 * std::log10(engine / muffled) + place + EngineLift(w, engine / exhaust, factory);
        sure = std::min(sure + seconds, kSure);
        db += seconds / sure * (std::clamp(goal - is, goal < 0 ? kLeast : 0.0f, kMost) - db);
    }
    float Db() const { return db; }
};
// Paused? Told: how long ago the race last told of its car, ms; looks: how often the game has looked at the controller since. While it stands still
// as a whole it does neither, and after a slow frame it may look twice before the race goes on
inline bool Paused(int64_t told, uint32_t looks) { return told >= 55 && looks >= 3; }
// An engine fills with air a little after the throttle opens. Without that, a tap of it at a change down was a bark at full power.
// And its plate takes a moment to shut: at once, the air on its way to it hits it like a hammer
inline float Filled(float was, float gas, float seconds) { return std::clamp(gas, was - seconds / 0.06f, was + seconds / 0.13f); }
// Off the throttle the engine and its intake all but stop, and with them goes what MotorGain made the car louder by: from behind, most cars fell
// 8 to 12 dB there where Gran Turismo 7's fall 5 to 7. And as the throttle opens, the pulses are at full strength before the car's loudness has
// come down to them: a bark, 6 dB over what follows. This holds the first up and the second down
class Coasting
{
    static constexpr float kMost = 10, kBark = 1.4f; // (dB; times as loud as under power)
    float pull = 0, now = 0, loose = 0;
    bool heard = false;

public:
    void Reset() { *this = {}; } // (another engine)
    // over: how much louder the car is heard than its parts are made, dB; loud: what is made at this moment to what the car's loudness goes by,
    // times; bark: the most that may be (more while something goes off in its exhaust). Returns what to make it louder by, times
    float Run(float over, float loud, float gas, float seconds, float bark = kBark)
    {
        now += (over - now) * (1 - std::exp(-seconds / 0.08f));
        if (gas > 0.9f)
            pull = heard ? pull + (over - pull) * (1 - std::exp(-seconds / 1.0f)) : over, heard = true;
        loose = gas < 0.6f ? 1 : loose * std::exp(-seconds / 0.25f);
        if (!heard)
            return 1;
        const float up = std::pow(10.0f, std::clamp(pull - now, 0.0f, kMost) * std::clamp(1 - gas, 0.0f, 1.0f) / 20);
        const float is = up * loud * std::pow(10.0f, (over - pull) / 20);
        return is > bark ? up * (1 + loose * (bark / is - 1)) : up;
    }
};
// The turbo's whistle, from behind: louder while the throttle is open, dB. (Not its valve, which has nothing to be heard over)
inline float WhistleLift(const Where& w, float gas) { return 5 * Behind(w) * std::clamp(gas, 0.0f, 1.0f); }

// A part of the sound on its way from there. What is wide of its middle (an exhaust's two sides) goes along with it
class Source
{
    static constexpr int kSize = 32768;
    static constexpr float kFrames = 48000 / 343.0f; // a metre
    struct Tap // one way to hear it
    {
        Aim now, to;
        float far1 = 5, far2 = 5, low[2]{};
        void Start(const Aim& a) { now = to = a, far1 = far2 = a.far_, low[0] = low[1] = 0; }
    } tap, last;
    float mid[kSize]{}, side[kSize]{};
    uint32_t at = 0;
    float fade = 1;
    bool any = false;

    static float Read(const float* line, uint32_t at, float ago)
    {
        const uint32_t n = uint32_t(ago);
        const float f = ago - float(n);
        const auto v = [&](uint32_t k) { return line[(at - n - k) & (kSize - 1)]; };
        const float a = v(0), b = v(1), c = v(2), d = v(3); // (between b and c)
        return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }
    void Hear(Tap& t, float times, float& l, float& r)
    {
        // The distance is told a picture at a time, and is made smooth three times over: a step in it would be heard as a note
        t.far1 += 0.0005f * (t.to.far_ - t.far1), t.far2 += 0.0005f * (t.far1 - t.far2), t.now.far_ += 0.0005f * (t.far2 - t.now.far_);
        constexpr float ease = 0.0008f;
        t.now.loud += ease * (t.to.loud - t.now.loud), t.now.left += ease * (t.to.left - t.now.left), t.now.right += ease * (t.to.right - t.now.right);
        t.now.dark += ease * (t.to.dark - t.now.dark), t.now.ears += ease * (t.to.ears - t.now.ears), t.now.spread += ease * (t.to.spread - t.now.spread);
        const float ago = 16 + t.now.far_ * kFrames;
        const float s = t.now.spread * Read(side, at, ago), a = t.now.left * Read(mid, at, ago + 0.5f * t.now.ears) + s, b = t.now.right * Read(mid, at, ago - 0.5f * t.now.ears) - s;
        t.low[0] += 0.23f * (a - t.low[0]), t.low[1] += 0.23f * (b - t.low[1]); // (2 kHz)
        l += times * t.now.loud * (a + t.now.dark * (t.low[0] - a)), r += times * t.now.loud * (b + t.now.dark * (t.low[1] - b));
    }

public:
    // cut: the camera is another one now
    void Go(const Aim& a, bool cut)
    {
        if (!any)
            tap.Start(a), any = true;
        else if (cut)
            last = tap, tap.Start(a), fade = 0;
        tap.to = a;
    }
    void Run(float m, float s, float& l, float& r)
    {
        mid[at & (kSize - 1)] = m, side[at & (kSize - 1)] = s;
        l = r = 0;
        if (fade < 1)
        {
            fade = std::min(1.0f, fade + 1 / 960.0f);
            Hear(last, 1 - fade, l, r);
        }
        Hear(tap, fade, l, r);
        at++;
    }
};

// The place about the car: the road, the barriers and the stands give a little of it back. It is what makes an engine sound loud
// without its being so, and a loud one (weight, 0 to 1) has more of it, longer and deeper.
class Surroundings
{
    static constexpr int kSize = 8192;
    float line[4][kSize]{}, low[4]{}, high = 0, weight = 0;
    uint32_t at = 0;

public:
    void Run(float in, float to, float& l, float& r)
    {
        static constexpr int kLong[4] = { 2027, 2801, 3803, 5051 }; // 42 to 105 ms
        weight += 0.0001f * (to - weight);
        high += (0.02f - 0.011f * weight) * (in - high); // (no bass: it would only be mud)
        const float back = 0.62f + 0.12f * weight, much = 0.20f + 0.07f * weight;
        float d[4], sum = 0;
        for (int i = 0; i < 4; i++)
            low[i] += 0.45f * (line[i][(at - kLong[i]) & (kSize - 1)] - low[i]), d[i] = low[i], sum += d[i];
        for (int i = 0; i < 4; i++)
            line[i][at & (kSize - 1)] = (in - high) + back * (d[i] - 0.5f * sum);
        at++, l = much * (d[0] - d[3]), r = much * (d[1] - d[2]);
    }
};

// A tunnel: its walls first, then the length of it. covered: 0 the open sky, 1 well inside. What is in it dies away by itself
class Tunnel
{
    static constexpr int kSize = 8192, kLines = 8;
    static constexpr int kLong[kLines] = { 1433, 1777, 2131, 2531, 2963, 3461, 3911, 4421 }; // 30 to 92 ms
    float line[kLines][kSize]{}, low[kLines]{}, keep[kLines]{}, walls[kSize]{};
    float high = 0, covered = 0;
    uint32_t at = 0;

public:
    Tunnel()
    {
        constexpr float kSeconds = 2.1f; // to a thousandth
        for (int i = 0; i < kLines; i++)
            keep[i] = std::pow(10.0f, -3 * float(kLong[i]) / (48000 * kSeconds));
    }
    void Clear()
    {
        for (auto& l : line)
            std::fill(std::begin(l), std::end(l), 0.0f);
        std::fill(std::begin(low), std::end(low), 0.0f), std::fill(std::begin(walls), std::end(walls), 0.0f), high = covered = 0;
    }
    void Run(float in, float to, float& l, float& r)
    {
        covered += 0.0004f * (to - covered); // (50 ms)
        in *= covered;
        high += 0.013f * (in - high); // (100 Hz)
        const float x = in - high;
        walls[at & (kSize - 1)] = x;
        const auto wall = [&](int ago) { return walls[(at - ago) & (kSize - 1)]; };
        float d[kLines], sum = 0;
        for (int i = 0; i < kLines; i++)
            low[i] += 0.42f * (line[i][(at - kLong[i]) & (kSize - 1)] - low[i]), d[i] = low[i], sum += d[i]; // (4 kHz: stone, not tiles)
        for (int i = 0; i < kLines; i++)
            line[i][at & (kSize - 1)] = x * (i & 1 ? 0.35f : -0.35f) + keep[i] * (d[i] - 0.25f * sum);
        at++;
        l = 0.34f * wall(631) + 0.24f * wall(1307) - 0.17f * wall(1931) + 0.5f * (d[0] - d[2] + d[4] - d[6]);
        r = 0.34f * wall(739) - 0.24f * wall(1171) + 0.17f * wall(2089) + 0.5f * (d[1] - d[3] + d[5] - d[7]);
    }
};
}
