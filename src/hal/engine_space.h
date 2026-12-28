#pragma once
// The place the simulated engine is heard in, beside the engine itself: 48 kHz. Firing Order gives the sound at the end of the pipe,
// and alone that is an exhaust in a vacuum: no car, no road, no wall. GT4's recordings have all that in them. What is made here is
// only added to the engine: the engine's own sound, and so each exhaust's, goes past it untouched.
//
//  - close by: the first forty milliseconds, in which the road and the car's body scatter the sound. On the car it comes from the body,
//    at once; from behind it from the road between, over a longer time. Many small echoes, other ones for each ear and as many
//    turned over as not, so that together they colour nothing
//  - the walls: the course's own (engine_course.h), one on each side: as late as the way there and back is long, as loud as that
//    way and the wall's height leave it, and on its own side
//  - shut in: in a tunnel, and a little between buildings, the sound goes round and dies away over a second or two
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "hal/engine_course.h"

namespace hal
{
class EngineSpace
{
    static constexpr int kSize = 16384, kTaps = 18, kLines = 8;
    static constexpr float kSound = 48000 / 343.0f; // samples a metre
    static constexpr float kClose = .38f, kWalls = .85f, kShut = .40f;

    float line[kSize]{}; // what the engine gave
    int at = 0;
    float Ago(int n) const { return line[(at - n) & (kSize - 1)]; }
    float Ago(float n) const
    {
        const int k = int(n);
        return Ago(k) + (Ago(k + 1) - Ago(k)) * (n - float(k));
    }

    struct Tap { int ago; float much; };
    std::array<Tap, kTaps> taps[2][2]; // [on the car, from behind][ear]
    float bass = 0, dull[2]{};

    struct Side
    {
        struct Head { float ago = 480, much = 0; } head[2]; // two, to go from one wall to the next: a jump would click, a slide howl
        int now = 0;
        float low = 0;
    } sides[2];

    static constexpr int kLong[kLines] = { 1033, 1327, 1601, 1873, 2203, 2539, 2843, 3221 }; // 21 to 67 ms
    float round[kLines][4096]{}, soft[kLines]{}, send = 0, near = 0;

    // A wall's echo: how late and how loud, to the engine's own sound
    static Side::Head Echo(float much, float away, float eye)
    {
        const float from = std::clamp(eye, 2.0f, 12.0f), way = std::sqrt(from * from + 4 * away * away);
        return { std::max((way - from) * kSound, 200.0f), much * std::min(from / way, .7f) * kWalls };
    }

public:
    EngineSpace()
    {
        uint32_t seed = 0xCFA6CF3F; // (of twelve thousand the one that colours an engine least)
        const auto random = [&] { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return float(seed >> 8) / 16777216; };
        for (int view = 0; view < 2; view++)
            for (auto& ear : taps[view])
            {
                const float first = view ? 190 : 60, last = view ? 1900 : 1150; // 4 to 40 ms, 1.2 to 24
                float power = 0;
                for (int i = 0; i < kTaps; i++)
                {
                    const float t = (float(i) + random()) / kTaps;
                    ear[i].ago = int(first + (last - first) * t * (.45f + .55f * t)); // (thinner as it goes)
                    ear[i].much = std::exp(-2.0f * t) * (i % 2 ? -1.0f : 1.0f) * (.7f + .3f * random());
                    power += ear[i].much * ear[i].much;
                }
                for (Tap& tap : ear)
                    tap.much /= std::sqrt(power);
            }
    }

    // in: the engine as it is heard, in the middle; l and r: what its place gives back. onCar: 1 with the eye in or on the car, 0 from
    // behind; eye: how far that is from the engine, m
    void Run(const float* in, float* l, float* r, int frames, const EngineAround& around, float onCar, float eye)
    {
        const float wide = std::clamp((20 - eye) / 12, 0.0f, 1.0f); // (from far off there is no left and right of the car)
        const Side::Head want[2] = { Echo(around.left, around.leftAway, eye), Echo(around.right, around.rightAway, eye) };
        const float wantSend = std::max(around.roof * (.35f + .65f * std::min(around.shut * 1.5f, 1.0f)), around.shut * .22f) * kShut;
        for (int s = 0; s < 2; s++)
        {
            Side& side = sides[s];
            const Side::Head& to = want[s];
            if (std::fabs(side.head[side.now].ago - to.ago) > 500 && to.much > 0 && side.head[!side.now].much < .001f) // another wall
                side.now = !side.now, side.head[side.now].ago = to.ago;
        }
        for (int i = 0; i < frames; i++, at = (at + 1) & (kSize - 1))
        {
            bass += .022f * (in[i] - bass); // (160 Hz: the bass comes back from nothing here, and would only be mud)
            line[at] = in[i] - bass;
            near += (onCar - near) * .0004f, send += (wantSend - send) * .0002f;

            float out[2]{};
            for (int ear = 0; ear < 2; ear++)
            {
                float a = 0, b = 0;
                if (near > .001f)
                    for (const Tap& t : taps[0][ear])
                        a += Ago(t.ago) * t.much;
                if (near < .999f)
                    for (const Tap& t : taps[1][ear])
                        b += Ago(t.ago) * t.much;
                dull[ear] += .55f * ((a * near + b * (1 - near)) - dull[ear]); // (6 kHz)
                out[ear] = dull[ear] * kClose;
            }
            for (int s = 0; s < 2; s++)
            {
                Side& side = sides[s];
                float sum = 0, other = 0;
                for (int h = 0; h < 2; h++)
                {
                    Side::Head& head = side.head[h];
                    const bool here = h == side.now;
                    head.much += ((here ? want[s].much : 0) - head.much) * .0006f;
                    if (here) // (a third of a second: the map of the walls goes by the metre, and each step would be heard as a howl)
                        head.ago += std::clamp((want[s].ago - head.ago) * .00007f, -.03f, .03f);
                    if (head.much < .0005f)
                        continue;
                    // (no mirror: a wall gives the sound back a little spread out, and duller)
                    sum += head.much * (.8f * Ago(head.ago) + .45f * Ago(head.ago + 83) - .35f * Ago(head.ago + 197));
                    other += head.much * (.8f * Ago(head.ago + 27) - .45f * Ago(head.ago + 131) + .35f * Ago(head.ago + 239));
                }
                side.low += .42f * (sum - side.low); // (4 kHz)
                out[s] += side.low * (.7f + .35f * wide), out[!s] += other * (.7f - .35f * wide);
            }
            {
                float d[kLines], sum = 0;
                for (int k = 0; k < kLines; k++)
                    soft[k] += .5f * (round[k][(at - kLong[k]) & 4095] - soft[k]), d[k] = soft[k], sum += d[k];
                sum *= 2.0f / kLines;
                const float into = line[at] * send;
                for (int k = 0; k < kLines; k++)
                    round[k][at & 4095] = into * (k & 1 ? -.5f : .5f) + (d[k] - sum) * Keep(k) + 1e-18f;
                out[0] += d[0] + d[2] - d[5] - d[7], out[1] += d[1] + d[3] - d[4] - d[6];
            }
            l[i] = out[0], r[i] = out[1];
        }
    }

private:
    static float Keep(int k) // 60 dB down after 1.7 s
    {
        static const std::array<float, kLines> keep = [] {
            std::array<float, kLines> v{};
            for (int i = 0; i < kLines; i++)
                v[i] = std::pow(10.0f, -3 * float(kLong[i]) / (48000 * 1.7f));
            return v;
        }();
        return keep[k];
    }
};
}
