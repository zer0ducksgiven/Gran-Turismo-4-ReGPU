#pragma once
// The sound lab's sliders (tools/engine-lab): what each does to an engine, and the file they are kept in. The lab and the
// game (engine_synth.cpp) both use this, so that they sound the same. Include after firing-order.cpp.
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace hal
{
// Up to kTone they are the engine's own and a change makes it anew; from there on they work on its sound, at once
enum Shape { kOpen, kWidth, kLength, kUneven, kThroat, kRasp, kBright, kBass, kHiss, kBangs, kRough, kCam, kIntake, kMech, kBoost, kLag, kWhistle, kRush, kValve,
    kTone, kLow = kTone, kGrowl, kBite, kAir, kGrit, kVolume, kShapes };
constexpr int kStages = 5; // stock, sports, semi-racing and racing exhaust, racing with a big turbo
struct ShapeInfo { const char* key; float low, high, at[kStages]; };
// 1: as the engine is described. The first column is the engine unchanged. The racing exhaust's was fitted to what was measured of
// six recordings of R34s with aftermarket ones: most of it between 100 and 640 Hz, and near the top of the revs the first and
// second orders of the crank as loud as the firing (third) one, which is the throaty howl. (Its treble is cut less than they ask:
// they were made with phones, from afar.)
constexpr ShapeInfo kShapeInfo[kShapes] = {
    { "open", 0, 1, { 0, 0.357f, 0.612f, 0.85f, 0.85f } },
    { "width", 0.6f, 1.6f, { 1, 1.23f, 1.4f, 1.55f, 1.55f } },
    { "length", 0.5f, 1.6f, { 1, 0.811f, 0.676f, 0.55f, 0.55f } },
    { "uneven", 0, 3, { 1, 0.916f, 0.856f, 0.8f, 0.8f } },
    { "throat", 0, 1.5f, { 0, 0.588f, 1.01f, 1.4f, 1.4f } },
    { "rasp", 0.3f, 2.2f, { 1, 1.34f, 1.58f, 1.8f, 1.8f } },
    { "bright", 0.4f, 3, { 1, 0.895f, 0.82f, 0.75f, 0.75f } },
    { "bass", 0, 3, { 1, 1.59f, 2.01f, 2.4f, 2.4f } },
    { "hiss", 0, 2.5f, { 1, 1.42f, 1.72f, 2, 2 } },
    { "bangs", 0, 1.5f, { 0.25f, 0.5f, 0.8f, 1.1f, 1.2f } },
    { "rough", 0, 6, { 1, 1.59f, 2.01f, 2.4f, 2.4f } },
    { "cam", 0, 24, { 0, 0, 0, 0, 0 } },
    { "intake", 0, 3, { 1, 0.79f, 0.64f, 0.5f, 0.5f } },
    { "mech", 0, 3, { 1, 1, 1, 1, 1 } },
    { "boost", 0.3f, 2, { 1, 1, 1, 1, 1.5f } },
    { "lag", 0.5f, 2, { 1, 1, 1, 1, 1.4f } },
    { "whistle", 0, 12, { 1, 1, 1.5f, 2, 5 } },
    { "rush", 0, 12, { 1, 1, 1.5f, 2, 4 } },
    { "valve", 0, 2, { 1, 1, 1, 2, 2 } }, // none, blow-off, flutter
    { "low", -18, 18, { 0, -2.1f, -3.6f, -5, -5 } },
    { "growl", -18, 18, { 0, 3.36f, 5.76f, 8, 8 } },
    { "bite", -18, 18, { 0, -0.4f, -1.2f, -2, -2 } },
    { "air", -18, 18, { 0, 0.6f, 1.3f, 2, 2 } },
    { "grit", 0, 1, { 0, 0.176f, 0.302f, 0.42f, 0.42f } },
    { "volume", -6, 6, { 0, 0.4f, 0.8f, 1.2f, 1.2f } }, // dB over the engine as sold
};
using Shaping = std::array<float, kShapes>;

struct ShapeSheet
{
    std::array<Shaping, kStages> at;
    int stage = 0;      // the one in hand
    bool follow = true; // the game plays that one, whatever the car has fitted
    ShapeSheet()
    {
        for (int s = 0; s < kStages; s++)
            for (int k = 0; k < kShapes; k++)
                at[s][k] = kShapeInfo[k].at[s];
    }
    // "key v v v v v" a line. False: a line it does not know (left for the caller), or a number that is none
    bool Line(const std::string& line)
    {
        std::istringstream in(line);
        std::string key;
        if (!(in >> key))
            return false;
        float v = 0;
        if (key == "stage" || key == "follow")
        {
            if (!(in >> v) || !std::isfinite(v))
                return false;
            if (key == "stage")
                stage = std::clamp(int(v), 0, kStages - 1);
            else
                follow = v != 0;
            return true;
        }
        for (int k = 0; k < kShapes; k++)
            if (key == kShapeInfo[k].key)
            {
                for (int s = 0; s < kStages && in >> v; s++)
                    if (std::isfinite(v))
                        at[s][k] = std::clamp(v, kShapeInfo[k].low, kShapeInfo[k].high);
                return true;
            }
        return false;
    }
    std::string Text() const
    {
        std::ostringstream out;
        out << "stage " << stage << "\nfollow " << int(follow) << "\n";
        for (int k = 0; k < kShapes; k++)
        {
            out << kShapeInfo[k].key;
            for (int s = 0; s < kStages; s++)
                out << ' ' << at[s][k];
            out << '\n';
        }
        return out.str();
    }
    const Shaping& For(int exhaust) const { return at[follow ? stage : std::clamp(exhaust, 0, 3)]; }
};

inline bool SameEngine(const Shaping& a, const Shaping& b) { return std::equal(a.begin(), a.begin() + kTone, b.begin()); }

inline void ShapeEngine(EngineSpec& s, const Shaping& v)
{
    double narrow = 1, mean = 0;
    size_t longest = 0;
    for (size_t i = 0; i < s.exhaust.size(); i++)
    {
        narrow = std::min(narrow, s.exhaust[i].dia);
        if (s.exhaust[i].len > s.exhaust[longest].len)
            longest = i;
    }
    for (size_t i = 0; i < s.exhaust.size(); i++)
    {
        PipeSpec& q = s.exhaust[i];
        const bool silencer = q.dia > narrow * 1.4 && i != longest;
        if (silencer)
            q.dia += (narrow * 1.15 - q.dia) * 0.9 * v[kOpen];
        q.dia *= v[kWidth];
        if (i == longest)
            q.len *= v[kLength];
        q.lossHz = std::clamp(q.lossHz * v[kBright] * (1 + (silencer ? 2.2 : 0.5) * v[kOpen]), 800.0, 15000.0);
        q.gain += (0.985 - std::min(q.gain, 0.985)) * 0.6 * v[kOpen];
    }
    for (const CylSpec& c : s.cyl)
        mean += c.headerLen / double(s.cyl.size());
    for (CylSpec& c : s.cyl)
        c.headerLen = std::max(0.15, mean + (c.headerLen - mean) * v[kUneven]);
    // A straight six's manifold: the end, middle and inner cylinders' pipes are each as long as their pair's, a turn of the
    // crank later. The more they differ, the more of the notes under the firing one: the throaty howl of a tuned RB
    if (v[kThroat] > 0 && s.cyl.size() == 6)
        for (size_t i = 0; i < 6; i++)
        {
            static const double pair[3] = { 1, 0.35, -0.6 };
            s.cyl[i].headerLen = std::max(0.12, s.cyl[i].headerLen + v[kThroat] * 0.6 * pair[i % 3]);
        }
    s.steep *= v[kRasp], s.deep *= v[kBass], s.exNoise *= v[kHiss], s.crackle = v[kBangs];
    s.bare = std::max(s.bare, 0.5 * v[kOpen]);
    s.burnVar *= v[kRough];
    if (s.kind == Kind::FourStroke)
        s.evc += v[kCam], s.ivo -= v[kCam];
    s.inLevel *= v[kIntake], s.mechLevel *= v[kMech];
    s.boostBar *= v[kBoost], s.spool *= v[kLag], s.whistle *= v[kWhistle], s.turboHiss *= v[kRush];
    if (s.blown == Blown::Turbo)
        s.bov = v[kValve] < 0.5f ? Valve::None : v[kValve] < 1.5f ? Valve::BlowOff : Valve::Flutter;
}

// The tone controls, on the finished sound: 48 kHz, stereo
class ShapeTone
{
    struct Band
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[2][2]{};
        void Set(int kind, double hz, double q, double db) // -1 low shelf, 0 bell, 1 high shelf (R. Bristow-Johnson)
        {
            const double A = std::pow(10, db / 40), w = 2 * 3.14159265358979 * hz / 48000, c = std::cos(w), al = std::sin(w) / (2 * q), r = 2 * std::sqrt(A) * al;
            double a0;
            if (!kind)
                a0 = 1 + al / A, b0 = 1 + al * A, b1 = a1 = -2 * c, b2 = 1 - al * A, a2 = 1 - al / A;
            else
            {
                const double e = -kind * c; // (a high shelf is a low one with cos turned over)
                a0 = A + 1 + (A - 1) * e + r, b0 = A * (A + 1 - (A - 1) * e + r), b2 = A * (A + 1 - (A - 1) * e - r), a2 = A + 1 + (A - 1) * e - r;
                b1 = kind < 0 ? 2 * A * (A - 1 - (A + 1) * c) : -2 * A * (A - 1 + (A + 1) * c);
                a1 = kind < 0 ? -2 * (A - 1 + (A + 1) * c) : 2 * (A - 1 - (A + 1) * c);
            }
            b0 /= a0, b1 /= a0, b2 /= a0, a1 /= a0, a2 /= a0;
        }
        double Run(double x, int ch)
        {
            const double y = b0 * x + z[ch][0];
            z[ch][0] = b1 * x - a1 * y + z[ch][1] + 1e-20, z[ch][1] = b2 * x - a2 * y;
            return y;
        }
    } bands[4];
    double power = 0, loud = 0, grit = 0, wantGrit = 0;

public:
    void Set(const Shaping& v)
    {
        bands[0].Set(-1, 110, 0.7, v[kLow]), bands[1].Set(0, 320, 0.8, v[kGrowl]), bands[2].Set(0, 2400, 0.8, v[kBite]), bands[3].Set(1, 6500, 0.7, v[kAir]);
        wantGrit = v[kGrit];
    }
    void Run(float* out, int frames)
    {
        for (int i = 0; i < frames; i++)
        {
            double x[2];
            for (int c = 0; c < 2; c++)
            {
                x[c] = out[i * 2 + c];
                for (Band& b : bands)
                    x[c] = b.Run(x[c], c);
            }
            // Grit: the pulses driven into a soft stop, a little lopsided, measured against how loud the engine is just then
            power += (0.5 * (x[0] * x[0] + x[1] * x[1]) - power) * 0.0001;
            grit += (wantGrit - grit) * 0.0005;
            const double size = 4 * std::sqrt(power) + 1e-5, push = 1 + 9 * grit, lean = 0.35 * grit;
            // (and the tips of the pulses are rounded: with an open exhaust's treble they are what is hard on the ear. Up at once
            // with the engine, or the first of a pull would be flattened)
            const double now = 0.5 * (x[0] * x[0] + x[1] * x[1]);
            loud += (now - loud) * (now > loud ? 0.002 : 0.0002);
            const double tip = 1.35 * std::sqrt(loud) + 1e-3;
            for (int c = 0; c < 2; c++)
            {
                if (std::abs(x[c]) > tip)
                    x[c] = std::copysign(tip + 0.8 * tip * std::tanh((std::abs(x[c]) - tip) / (0.8 * tip)), x[c]);
                const double hard = (std::tanh(push * x[c] / size + lean) - std::tanh(lean)) * size / std::sqrt(push) * 0.9;
                out[i * 2 + c] = float(x[c] + (hard - x[c]) * std::min(1.0, grit * 2.5));
            }
        }
    }
};

// The engine between the speakers: 48 kHz, stereo. One exhaust comes out of Firing Order in the middle, and two banks that fire
// in turn come out against each other, which is hollow. Here all have one width: what is short of it is made of the engine's own
// sound, and goes to one side as it comes off the other, so that the two together are as before. The notes of the engine are a
// quarter turn away from the middle's: they reach the two ears at other times and as loud, or each would lean to a side of
// its own and wander as the revs climb. What is over them is spread over some 20 ms.
class Wide
{
    struct Pass
    {
        std::vector<float> line;
        float g;
        size_t at = 0;
        Pass(size_t n, float gain) : line(n), g(gain) {}
        float Run(float x)
        {
            const float was = line[at], y = was - g * x;
            line[at] = x + g * y;
            if (++at == line.size())
                at = 0;
            return y;
        }
    } pass[4] = { { 149, 0.6f }, { 271, 0.55f }, { 89, 0.6f }, { 431, 0.5f } };
    struct Turn // (O. Niemitalo's pair of all-passes, a quarter turn apart from 20 Hz up)
    {
        float a[4], x[4][2]{}, y[4][2]{};
        float Run(float in)
        {
            for (int k = 0; k < 4; k++)
            {
                const float out = a[k] * (in + y[k][1]) - x[k][1];
                x[k][1] = x[k][0], x[k][0] = in, y[k][1] = y[k][0], y[k][0] = out, in = out;
            }
            return in;
        }
    } middle{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } }, quarter{ { 0.161758498f, 0.733028932f, 0.945349700f, 0.990599156f } },
        sides{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } };
    float late = 0, lateSide = 0, low = 0, low2 = 0, bass = 0, high = 0, high2 = 0, midPow = 0, sidePow = 0, gain = 1;

public:
    void Run(float* out, int frames)
    {
        constexpr float kSide = 0.40f; // (the sides' power to the middle's)
        for (int i = 0; i < frames; i++)
        {
            const float in = 0.5f * (out[i * 2] + out[i * 2 + 1]), was = 0.5f * (out[i * 2] - out[i * 2 + 1]);
            const float mid = late, own = lateSide;
            late = middle.Run(in), lateSide = sides.Run(was);
            float notes = quarter.Run(in), far = in;
            bass += 0.0105f * (notes - bass), notes -= bass; // (under 80 Hz it stays in the middle)
            low += 0.1f * (notes - low), low2 += 0.1f * (low - low2);
            high += 0.1f * (far - high), far -= high, high2 += 0.1f * (far - high2), far -= high2;
            for (Pass& p : pass)
                far = p.Run(far);
            float side = own + 0.55f * (low2 + far);
            midPow += (mid * mid - midPow) * 0.0001f, sidePow += (side * side - sidePow) * 0.0001f;
            const float want = std::clamp(std::sqrt(kSide * (midPow + 1e-12f) / (sidePow + 1e-12f)), 0.4f, 1.6f);
            gain += (want - gain) * 0.0005f;
            side *= gain;
            out[i * 2] = mid + side, out[i * 2 + 1] = mid - side;
        }
    }
};

// A sheet's tone (none: flat) with what a silencer takes off the top. Not much of the air: that is what tells an open sound
// from a muffled one, and the recordings of real cars have it (28 dB under the whole over 4 kHz). The softness is in the pulses.
inline Shaping Silenced(Shaping v, bool flat, double much)
{
    if (flat)
        v = {};
    const float m = float(much);
    v[kLow] += 2.2f * m, v[kGrowl] += m, v[kBite] += 0.3f - 3.8f * m, v[kAir] += 1 - m;
    return v;
}

struct MadeEngine
{
    std::unique_ptr<Engine> engine;
    std::unique_ptr<Studio> studio;
};
inline MadeEngine MakeEngine(const EngineSpec& spec)
{
    MadeEngine m{ std::make_unique<Engine>(spec), std::make_unique<Studio>() };
    m.engine->warmStart();
    m.studio->volume = 0.04, m.studio->levelControl = 0; // (clean, and as loud as the engine is: the level is made after)
    return m;
}
}
