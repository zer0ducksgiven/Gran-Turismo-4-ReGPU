#pragma once
// The course's own walls in the simulated engine's sound: 48 kHz. One echo from each side of the car, as late as the way there and back
// is long, as loud as that way and the wall's height leave it, and on its own side. It is only added: the engine goes past it untouched.
// (What the place gives back anywhere, and tunnels: engine_space.h.)
#include <algorithm>
#include <cmath>

#include "hal/engine_course.h"

namespace hal
{
class Walls
{
    static constexpr int kSize = 16384;
    static constexpr float kSound = 48000 / 343.0f; // samples a metre
    static constexpr float kLoud = .85f;

    float line[kSize]{}; // what the engine gave
    int at = 0;
    float bass = 0;
    float Ago(float n) const
    {
        const int k = int(n);
        const float a = line[(at - k) & (kSize - 1)];
        return a + (line[(at - k - 1) & (kSize - 1)] - a) * (n - float(k));
    }
    struct Side
    {
        struct Head { float ago = 480, much = 0; } head[2]; // two, to go from one wall to the next: a jump would click, a slide howl
        int now = 0;
        float low = 0;
    } sides[2];

    // A wall's echo: how late and how loud, to the engine's own sound
    static Side::Head Echo(float much, float away, float eye)
    {
        const float from = std::clamp(eye, 2.0f, 12.0f), way = std::sqrt(from * from + 4 * away * away);
        return { std::max((way - from) * kSound, 200.0f), much * std::min(from / way, .7f) * kLoud };
    }

public:
    // in: the engine as it is heard, in the middle; l and r: what the walls give back. eye: how far it is from the car, m;
    // along: the way the camera looks to the way the car points: 1 from behind it, -1 from ahead of it (the sides change places)
    void Run(const float* in, float* l, float* r, int frames, const EngineAround& around, float eye, float along)
    {
        const float open = 1 - around.roof; // (a tunnel has its own: hal::Tunnel)
        const float wide = std::clamp((20 - eye) / 12, 0.0f, 1.0f) * std::clamp(along, -1.0f, 1.0f); // (from far off there is no left and right of the car)
        const Side::Head want[2] = { Echo(around.left * open, around.leftAway, eye), Echo(around.right * open, around.rightAway, eye) };
        for (int s = 0; s < 2; s++)
        {
            Side& side = sides[s];
            if (std::fabs(side.head[side.now].ago - want[s].ago) > 500 && want[s].much > 0 && side.head[!side.now].much < .001f) // another wall
                side.now = !side.now, side.head[side.now].ago = want[s].ago;
        }
        for (int i = 0; i < frames; i++, at = (at + 1) & (kSize - 1))
        {
            bass += .0118f * (in[i] - bass); // (90 Hz: the bass comes back from nothing here, and would only be mud)
            line[at] = in[i] - bass;
            float out[2]{};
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
            l[i] = out[0], r[i] = out[1];
        }
    }
};
}
