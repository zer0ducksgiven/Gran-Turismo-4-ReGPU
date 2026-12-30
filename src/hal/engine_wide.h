#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hal
{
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
        sides{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } }, others{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } }, whole{ { 0.479400865f, 0.876218494f, 0.976597590f, 0.997499256f } };
    float rest[kSize]{};
    int restAt = 0;
    float mids[kSize]{}, alls[kSize]{}, owns[kSize]{}, turned[kSize]{}, thin[kSize]{};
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
    // sides are its own pipes' already). What it leaves of the sides is not brought up. part: what else is heard in the middle, whose sides are made too
    void Run(float* out, int frames, bool recorded = false, const float* part = nullptr)
    {
        constexpr float kSide = 0.25f; // (the sides' power to the middle's)
        const float ofNotes = recorded ? 0.06f : 0.2f, ofHiss = recorded ? 0.3f : 0.32f, most = recorded ? 1.0f : 1.3f, from = recorded ? 0.34f : 0.17f;
        for (int i = 0; i < frames; i++, at = (at + 1) & (kSize - 1))
        {
            const auto of = [this](const float* line, int ago) { return line[(at - ago) & (kSize - 1)]; };
            const float in = 0.5f * (out[i * 2] + out[i * 2 + 1]);
            mids[(at + 1) & (kSize - 1)] = middle.Run(in); // (that all-pass is a sample ahead of the other)
            owns[(at + 1) & (kSize - 1)] = sides.Run(0.5f * (out[i * 2] - out[i * 2 + 1]));
            const float all = in + (part ? part[i] : 0);
            alls[(at + 1) & (kSize - 1)] = part ? whole.Run(all) : mids[(at + 1) & (kSize - 1)];
            turned[at] = quarter.Run(all);
            thin[at] = 0.5f * of(turned, kStep) - 0.25f * (of(turned, 0) + of(turned, 2 * kStep)); // (without the bass, and kStep later)
            constexpr int kMid = kFar + kStep;
            const float mid = of(alls, kMid), turn = of(turned, kMid), own = of(mids, kMid);
            const float notes = of(thin, kFar - kNear) + of(thin, kFar + kNear) - of(thin, 0) - of(thin, 2 * kFar);
            const float hiss = of(alls, kMid - kNear) + of(alls, kMid + kNear) - of(alls, kStep) - of(alls, kMid + kFar);
            low += 0.17f * (notes - low), high += from * (hiss - high); // (from 1.4 kHz on it is the level that places a sound, not the time)
            float side = of(owns, kMid) + ofNotes * low + ofHiss * (hiss - high);
            midPow += (mid * mid - midPow) * 0.0001f, level += (mid * side - level) * 0.0001f, time += (turn * side - time) * 0.0001f;
            side -= mid * std::clamp(level / (midPow + 1e-12f), -0.8f, 0.8f) + turn * std::clamp(time / (midPow + 1e-12f), -0.8f, 0.8f);
            sidePow += (side * side - sidePow) * 0.0001f;
            const float want = std::clamp(std::sqrt(kSide * (midPow + 1e-12f) / (sidePow + 1e-12f)), 0.4f, most);
            gain += (want - gain) * 0.0005f;
            side *= gain;
            out[i * 2] = own + side, out[i * 2 + 1] = own - side;
        }
    }
};
}
