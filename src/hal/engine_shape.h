#pragma once
// The sound lab's sliders (tools/engine-lab): what each does to an engine, and the file they are kept in. The lab and the
// game (engine_synth.cpp) both use this, so that they sound the same. Include after firing-order.cpp.
#include "engine_body.h"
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
    { "bite", -18, 18, { 0, -1.2f, -2.6f, -4, -4 } },
    { "air", -18, 18, { 0, 0, -0.2f, -0.5f, -0.5f } },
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
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[3][2]{};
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
    double power = 0, grit = 0, wantGrit = 0;

public:
    void Set(const Shaping& v)
    {
        bands[0].Set(-1, 110, 0.7, v[kLow]), bands[1].Set(0, 320, 0.8, v[kGrowl]), bands[2].Set(0, 2400, 0.8, v[kBite]), bands[3].Set(1, 6500, 0.7, v[kAir]);
        wantGrit = v[kGrit];
    }
    void Same(float* part, int frames) // to a part of that sound (one channel) what is done to the whole, but for the grit
    {
        for (int i = 0; i < frames; i++)
        {
            double x = part[i];
            for (Band& b : bands)
                x = b.Run(x, 2);
            part[i] = float(x);
        }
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
            for (int c = 0; c < 2; c++)
            {
                const double hard = (std::tanh(push * x[c] / size + lean) - std::tanh(lean)) * size / std::sqrt(push) * 0.9;
                out[i * 2 + c] = float(x[c] + (hard - x[c]) * std::min(1.0, grit * 2.5));
            }
        }
    }
};

// Loudness as it is heard: ITU-R BS.1770's weighting at 48 kHz, so an engine with more bass is not taken for a louder one
struct Heard
{
    float a[2]{}, b[2]{};
    float Run(float x)
    {
        float y = 1.53512486f * x + a[0];
        a[0] = -2.69169619f * x + 1.69065929f * y + a[1], a[1] = 1.19839281f * x - 0.73248077f * y;
        const float z = y + b[0];
        b[0] = -2 * y + 1.99004745f * z + b[1], b[1] = y - 0.99007225f * z;
        return z;
    }
};
// What is over 2 kHz: a Butterworth high pass at 48 kHz
struct Over2k
{
    float z[2]{};
    float Run(float x)
    {
        const float y = 0.83089802f * x + z[0];
        z[0] = -1.66179604f * x + 1.63299316f * y + z[1], z[1] = 0.83089802f * x - 0.69059892f * y;
        return y;
    }
};

// The least edge an engine has: 48 kHz, stereo. The tyres, the wind and the rain are mostly over 1.5 kHz, and an engine with little
// there is lost under them, however loud it is by itself: the smooth ones as sold (a V12, a V6) had 5 to 8 dB less of it than
// GT4's recordings, and were a third harder to hear. What an engine is short of is added from 1.8 kHz up. It is found out under
// power, over a second or two, and kept: so it is one setting for each engine, and the sound still goes dull as the throttle shuts.
class Edge
{
    float low[3]{}, whole = 0, highs = 0, more = 0.3f;
    Heard heard[2];
    Over2k over[2];

public:
    static constexpr float kLeast = -14; // dB, what is over 2 kHz to the whole as heard: the middle of GT4's is -10 to -15
    void Reset() { *this = {}; } // (another engine)
    float Added() const { return 20 * std::log10(1 + more); }
    // part: a part of the sound (one channel) that has done to it what the whole has
    void Run(float* out, int frames, float gas, float* part = nullptr)
    {
        if (part)
            for (int i = 0; i < frames; i++)
                low[2] += 0.2100f * (part[i] - low[2]), part[i] += more * (part[i] - low[2]);
        float w = 0, h = 0;
        for (int i = 0; i < frames; i++)
            for (int c = 0; c < 2; c++)
            {
                float& x = out[i * 2 + c];
                low[c] += 0.2100f * (x - low[c]); // (1.8 kHz)
                x += more * (x - low[c]);
                const float k = heard[c].Run(x), o = over[c].Run(x);
                w += k * k, h += o * o;
            }
        if (gas < 0.5f || w <= 0)
            return;
        const float ease = 1 - std::exp(-float(frames) / 48000 / 0.7f);
        whole += (w - whole) * ease, highs += (h - highs) * ease;
        const float is = 10 * std::log10(highs / (whole + 1e-20f) + 1e-9f);
        more = std::clamp(more + (kLeast - is) * 0.12f * (1 + more) * ease, 0.0f, 0.8f); // (5 dB at most: more of it is a rasp)
    }
};

// The engine between the speakers: 48 kHz, stereo. One exhaust comes out of Firing Order in the middle, and two banks that fire
// in turn come out against each other, which is hollow. Here all have one width: what is short of it is made of the engine's own
// sound, and goes to one side as it comes off the other, so that the two together are as before. No side may come first or be
// louder for it, or the car seems to stand there: the notes' part is a quarter turn from the middle (as loud in both ears) and
// changes the ear that has it first every 100 Hz or so, the bass is left where it is, and what leans to a side even so is taken out.
class Wide
{
    static constexpr int kNear = 127, kFar = 353, kStep = 34, kSize = 1024; // 2.6 and 7.4 ms, either side of the middle's time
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
        sides{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } }, others{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } };
    float rest[kSize]{};
    int restAt = 0;
    float mids[kSize]{}, owns[kSize]{}, turned[kSize]{}, thin[kSize]{};
    int at = 0;
    float low = 0, high = 0, midPow = 0, sidePow = 0, level = 0, time = 0, gain = 1;

public:
    void Same(float* part, int frames) // what is to be heard with it, but not widened: kept in step with the middle
    {
        for (int i = 0; i < frames; i++, restAt = (restAt + 1) & (kSize - 1))
        {
            rest[(restAt + 1) & (kSize - 1)] = others.Run(part[i]);
            part[i] = rest[(restAt - kFar - kStep) & (kSize - 1)];
        }
    }
    // recorded: as wide as a recorded engine is, whose notes are all but in the middle and whose hiss is about one (the simulated engine's: its two
    // sides are its own pipes' already). What it leaves of the sides is not brought up
    void Run(float* out, int frames, bool recorded = false)
    {
        constexpr float kSide = 0.25f; // (the sides' power to the middle's)
        const float ofNotes = recorded ? 0.12f : 0.2f, ofHiss = recorded ? 0.6f : 0.32f, most = recorded ? 1.0f : 1.3f, from = recorded ? 0.34f : 0.17f;
        for (int i = 0; i < frames; i++, at = (at + 1) & (kSize - 1))
        {
            const auto of = [this](const float* line, int ago) { return line[(at - ago) & (kSize - 1)]; };
            const float in = 0.5f * (out[i * 2] + out[i * 2 + 1]);
            mids[(at + 1) & (kSize - 1)] = middle.Run(in); // (that all-pass is a sample ahead of the other)
            owns[(at + 1) & (kSize - 1)] = sides.Run(0.5f * (out[i * 2] - out[i * 2 + 1]));
            turned[at] = quarter.Run(in);
            thin[at] = 0.5f * of(turned, kStep) - 0.25f * (of(turned, 0) + of(turned, 2 * kStep)); // (without the bass, and kStep later)
            constexpr int kMid = kFar + kStep;
            const float mid = of(mids, kMid), turn = of(turned, kMid);
            const float notes = of(thin, kFar - kNear) + of(thin, kFar + kNear) - of(thin, 0) - of(thin, 2 * kFar);
            const float hiss = of(mids, kMid - kNear) + of(mids, kMid + kNear) - of(mids, kStep) - of(mids, kMid + kFar);
            low += 0.17f * (notes - low), high += from * (hiss - high); // (from 1.4 kHz on it is the level that places a sound, not the time)
            float side = of(owns, kMid) + ofNotes * low + ofHiss * (hiss - high);
            midPow += (mid * mid - midPow) * 0.0001f, level += (mid * side - level) * 0.0001f, time += (turn * side - time) * 0.0001f;
            side -= mid * std::clamp(level / (midPow + 1e-12f), -0.8f, 0.8f) + turn * std::clamp(time / (midPow + 1e-12f), -0.8f, 0.8f);
            sidePow += (side * side - sidePow) * 0.0001f;
            const float want = std::clamp(std::sqrt(kSide * (midPow + 1e-12f) / (sidePow + 1e-12f)), 0.4f, most);
            gain += (want - gain) * 0.0005f;
            side *= gain;
            out[i * 2] = mid + side, out[i * 2 + 1] = mid - side;
        }
    }
};

// No engine is to hurt, whatever is fitted to it: 48 kHz, stereo. What is hard on the ear is how much of a sound lies from 1.5 to
// 6 kHz, where hearing is keenest, and the fizz over that. Both are held to a share of the whole; an engine that keeps under
// it goes through unchanged. It turns down slowly: as fast as the beat, it would crunch.
class Soften
{
    struct Pass // (R. Bristow-Johnson) high: only what is over hz; else only what is about it
    {
        double b0, b1, b2, a1, a2, z[3][2]{};
        Pass(bool high, double hz, double q)
        {
            const double w = 2 * 3.14159265358979 * hz / 48000, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al;
            b0 = (high ? (1 + c) / 2 : al) / a0, b1 = (high ? -1 - c : 0) / a0, b2 = high ? b0 : -b0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
        }
        double Run(double x, int ch = 0)
        {
            const double y = b0 * x + z[ch][0];
            z[ch][0] = b1 * x - a1 * y + z[ch][1] + 1e-20, z[ch][1] = b2 * x - a2 * y;
            return y;
        }
    };
    Pass about{ false, 2900, 0.6 }; // what is turned down: this, and all from 5 kHz up (gently: a steep one turns the phase, and takes off nothing)
    double under[3]{};
    Pass clear{ true, 250, 0.6 }, bites{ true, 1500, 0.7 }, fizzes{ true, 6500, 0.54 }, fizzes2{ true, 6500, 1.31 }; // what is measured
    double all = 0, bitePow = 0, fizzPow = 0, biteDown = 0, fizzDown = 0, bite = 1, fizz = 1, toBite = 1, toFizz = 1;

public:
    static constexpr double kBiteMost = -10.8, kFizzMost = -30.0; // dB to the whole
    // part: a part of the sound (one channel) that has done to it what the whole has
    void Run(float* out, int frames, float* part = nullptr)
    {
        for (int i = 0; i < frames; i++)
        {
            double sum = 0;
            bite += (toBite - bite) * 0.005, fizz += (toFizz - fizz) * 0.005;
            for (int c = 0; c < 2; c++)
            {
                double y = out[i * 2 + c];
                y += (bite - 1) * about.Run(y, c);
                under[c] += 0.48 * (y - under[c]), y += (fizz - 1) * (y - under[c]);
                out[i * 2 + c] = float(y), sum += 0.5 * y;
            }
            if (part)
            {
                double y = part[i];
                y += (bite - 1) * about.Run(y, 2);
                under[2] += 0.48 * (y - under[2]), y += (fizz - 1) * (y - under[2]);
                part[i] = float(y);
            }
            const double w = clear.Run(sum), b = bites.Run(w), f = fizzes2.Run(fizzes.Run(w)); // (the bass is heard far less, and covers nothing of this)
            all += (w * w - all) * 0.0003, bitePow += (b * b - bitePow) * 0.0003, fizzPow += (f * f - fizzPow) * 0.0003; // (70 ms)
        }
        if (!std::isfinite(all + about.z[0][0] + about.z[1][0] + under[0] + under[1] + about.z[2][0] + under[2]))
        {
            *this = {};
            return;
        }
        if (all < 1e-13) // (silence)
            return;
        const double step = 6.0 * frames / 48000; // (a sixth of a second)
        const auto hold = [&](double pow, double most, double& down) { down = std::clamp(down + (10 * std::log10(pow / all + 1e-9) - most) * step, 0.0, 15.0); };
        hold(bitePow, kBiteMost, biteDown), hold(fizzPow, kFizzMost, fizzDown);
        toBite = std::pow(10, -biteDown / 20), toFizz = std::pow(10, -fizzDown / 20);
    }
};

// A sheet's tone (none: flat) with what a silencer takes off the top. Not much of the air: that is what tells an open sound
// from a muffled one, and the recordings of real cars have it (28 dB under the whole over 4 kHz).
inline Shaping Silenced(Shaping v, bool flat, double much)
{
    if (flat)
        v = {};
    const float m = float(much);
    v[kLow] += 2.2f * m, v[kGrowl] += m, v[kBite] -= 5.5f * m, v[kAir] -= 2.5f * m;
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
    if (BodyOn())
        m.studio->ground(0.09); // (always as late, it made every engine louder about 530 Hz and quieter about 130: a pipe's sound)
    m.studio->volume = 0.04, m.studio->levelControl = 0; // (clean, and as loud as the engine is: the level is made after)
    return m;
}
}
