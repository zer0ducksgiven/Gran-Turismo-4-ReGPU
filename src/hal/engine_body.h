#pragma once
// The car around the simulated engine's exhaust: 48 kHz, stereo. Firing Order gives what leaves the pipe, and that alone is hollow: clean notes
// with nothing between them, most of them from 500 to 900 Hz, and little under 250 Hz where a car's body and silencer sound along.
// Beside GT4's recordings of six cars, all of them had that in common. What is done about it is the same for every engine, so what tells
// one from another, and one exhaust from the next, stays.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace hal
{
// (a test: GT4_ENGINE_BODY=0 leaves all of it out)
inline bool BodyOn()
{
    static const bool on = [] { const char* e = getenv("GT4_ENGINE_BODY"); return !e || *e != '0'; }();
    return on;
}

// A road car's exhaust as sold, on its way out: a real one is mild, and as deep and loud as the others it covers the engine and the
// intake. Only the exhaust's part goes through it, once the car's loudness is settled, so what else is heard stays as loud as it was.
// One channel
class MildExhaust
{
    static constexpr float kLoud = 0.71f, kDeep = 0.56f; // (-3 dB, and -5 more for what is deep)
    static constexpr float kStep = 0.0327f;             // (a one-pole low-pass at 250 Hz: in step with what it is taken from)
    float low = 0;

public:
    // much: 1 as sold, 0 leaves it alone
    float Run(float x, float much)
    {
        low += kStep * (x - low);
        return x + much * (kLoud * (x - (1 - kDeep) * low) - x);
    }
};

class EngineBody
{
    struct Pass // (R. Bristow-Johnson)
    {
        enum Kind { High, Low, Band, Bell };
        double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
        Pass(Kind kind, double hz, double q, double db = 0)
        {
            const double w = 6.283185307179586 * hz / 48000, c = std::cos(w), al = std::sin(w) / (2 * q), A = std::pow(10, db / 40), a0 = kind == Bell ? 1 + al / A : 1 + al;
            b0 = kind == Bell ? 1 + al * A : kind == Band ? al : (kind == High ? 1 + c : 1 - c) / 2;
            b1 = kind == Bell ? -2 * c : kind == Band ? 0 : kind == High ? -1 - c : 1 - c;
            b2 = kind == Bell ? 1 - al * A : kind == Band ? -al : b0;
            b0 /= a0, b1 /= a0, b2 /= a0, a1 = -2 * c / a0, a2 = (kind == Bell ? 1 - al / A : 1 - al) / a0;
        }
        double Run(double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2 + 1e-20, z2 = b2 * x - a2 * y;
            return y;
        }
    };
    struct Tone
    {
        Pass deep{ Pass::High, 58, .7 }, body{ Pass::Bell, 165, 1.1, 4 }, pipe{ Pass::Bell, 620, .8, -4 }; // (dB; with 6 a big exhaust was one deep note, and little else was heard from behind the car)
        double Run(double x) { return pipe.Run(body.Run(deep.Run(x))); }
    } tones[3]; // (left, right, and a part of the sound)
    // The gas and the shell of the silencer: noise that comes with each pulse, and sounds along where the body does
    Pass pulses{ Pass::Low, 970, .72 }, shell{ Pass::Band, 196, .9 }, rush{ Pass::Low, 1020, .67 };
    uint32_t seed = 0x638D37A1;
    double wind = 0;
    // The two banks of a V fire in turn, and their low notes come out against each other: in the two ears together there is little left
    struct Meter
    {
        Pass a{ Pass::Band, 293, 2.4 }, b{ Pass::Band, 293, 2.4 };
        double power = 0;
        double Run(double x) { x = b.Run(a.Run(x)); return power += .00026 * (x * x - power); }
    } middles, sides;
    Pass turn{ Pass::Low, 325, .7 }, thin{ Pass::Band, 295, 1 };
    double fold = 0;
    // What is turned into the middle is the sides' own sound, and one ear would have more of it than the other: that is taken off again
    Pass low{ Pass::Low, 325, .7 }, lowSide{ Pass::Low, 325, .7 };
    double both = 0, one = 0;
    Pass bodyOff{ Pass::Bell, 165, 1.1, -4 }, pipeOff{ Pass::Bell, 620, .8, 4 };

    // The factory turbo sixes can ring louder at twice the firing frequency than at the firing note.
    // Measured under power in chase view, 450–1000 Hz relative to 180–450 Hz. Keep the exhaust
    // and intake/block separate, before the mixer measures their levels and places them.
    struct SixTone
    {
        Pass note[3], ring[3];
        float lining;
        Pass silencer[2] = { { Pass::Low, 2900, .7 }, { Pass::Low, 2900, .7 } };
        float amount = 0;
        float Run(float x, int channel)
        {
            double y = ring[channel].Run(note[channel].Run(x));
            if (channel < 2)
                y += lining * (silencer[channel].Run(y) - y);
            return x + amount * (float(y) - x);
        }
    };
    std::optional<SixTone> six;
    // The air between the notes of a factory turbo's exhaust, in step with the pulses. Open pipes lose this
    // muffled sound and let more of the sharp edge through instead.
    struct Airflow
    {
        float lining, from, over; // (it comes in from these revs, over so many)
        Pass air{ Pass::Band, 1250, 1.15 }, air2{ Pass::Band, 1250, 1.15 };
        float amount = 0;
        double Run(double flow, float rpm)
        {
            amount += .001f * (std::clamp((rpm - from) / over, 0.0f, 1.0f) - amount);
            return .85 * lining * amount * air2.Run(air.Run(flow));
        }
    };
    std::optional<Airflow> airflow;

public:
    // The racing RB26 already has the desired balance. The 2JZ still rings with an open pipe.
    void SetSixTone(std::string_view code, int stage)
    {
        six.reset();
        const bool rb = code == "RB26DETT";
        if ((!rb && code != "2JZ-GTE") || (rb && stage >= 3))
            return;
        const double open = stage / 3.0;
        const Pass note(Pass::Bell, rb ? 350 : 305, 1.5, rb ? 6 * (1 - open) : 6 - 3 * open);
        const Pass exhaust(Pass::Bell, rb ? 760 : 735, 1.3, rb ? -14 * (1 - open) : -14 + 6 * open);
        const Pass engine(Pass::Bell, rb ? 760 : 735, 1.3, rb ? -17 * (1 - open) : -11 + 5 * open);
        six = SixTone{ { note, note, note }, { exhaust, exhaust, engine }, float(1 - open) };
    }

    // top: its rev limit
    void SetAirflow(int stage, float top)
    {
        airflow = Airflow{ 1 - std::clamp(stage, 0, 3) / 3.0f, .4f * top, .35f * top };
    }

    void BalanceSix(float* out, float* front, int frames, float rpm)
    {
        if (!six || !BodyOn())
            return;
        const float target = std::clamp((rpm - 3000) / 2500, 0.0f, 1.0f);
        for (int i = 0; i < frames; i++, out += 2)
        {
            six->amount += .001f * (target - six->amount); // smooth over 21 ms, including gear changes
            out[0] = six->Run(out[0], 0);
            out[1] = six->Run(out[1], 1);
            front[i] = six->Run(front[i], 2);
        }
    }

    // part: a part of the sound (one channel) that has the same tone. The noise is not its own: it is the rest's, the exhaust's
    void Run(float* out, int frames, float* part = nullptr, float rpm = 0)
    {
        if (!BodyOn())
            return;
        for (int i = 0; part && i < frames; i++)
            part[i] = float(tones[2].Run(part[i]));
        for (int i = 0; i < frames; i++, out += 2)
        {
            const double l = tones[0].Run(out[0]), r = tones[1].Run(out[1]);
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            wind += .046 * (double(seed) / 2147483648.0 - 1 - wind);
            const double flow = pulses.Run(.5 * (l + r)) * wind * 11.29, gas = rush.Run(flow);
            const double rough = .17 * gas + .41 * shell.Run(gas) + (airflow ? airflow->Run(flow, rpm) : 0);
            out[0] = float(l + rough), out[1] = float(r + rough);
        }
    }
    // The engine's own part, once it is by itself: a block and an intake have no silencer about them. So it keeps the middle, where the
    // exhaust now leaves room for it, and the deep notes stay the exhaust's
    void Bare(float* part, int frames)
    {
        if (!BodyOn())
            return;
        for (int i = 0; i < frames; i++)
            part[i] = float(pipeOff.Run(bodyOff.Run(part[i])));
    }
    // After the engine has its width (hal::Wide): low notes that are more in the sides than in the middle are turned into it
    // part: what of the sound is not in out (one channel, in the middle)
    void Together(float* out, int frames, const float* part = nullptr)
    {
        if (!BodyOn())
            return;
        for (int i = 0; i < frames; i++, out += 2)
        {
            const double side = .5 * (out[0] - out[1]), m = middles.Run(.5 * (out[0] + out[1]) + (part ? part[i] : 0)), s = sides.Run(side);
            fold += .00046 * (std::clamp(2.2 * (s - .68 * m) / (s + m + 1e-14), 0., 1.) - fold);
            const double add = -.85 * fold * turn.Run(side), less = .391 * fold * thin.Run(side);
            out[0] += float(add - less), out[1] += float(add + less);
            const double a = low.Run(.5 * (out[0] + out[1]) + (part ? part[i] : 0)), d = lowSide.Run(.5 * (out[0] - out[1]));
            one += .00012 * (a * d - one), both += .00012 * (a * a - both); // (a sixth of a second)
            const double off = std::clamp(one / (both + 1e-14), -1., 1.) * a;
            out[0] -= float(off), out[1] += float(off);
        }
    }
};
}
