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
    // The other road cars' engines, a family at a time: what Gran Turismo 7's own exhausts of 30 cars have, in the upper half of the
    // revs from behind the car, that the simulated ones have not. Nearly all of them lack the deep notes and have too much around 600 Hz.
    struct Family
    {
        int engine; // (engine_match.h)
        bool turbo;
        float hz[3];
        float sold[3], racing[3]; // (dB, with the exhaust as sold and with a racing one)
    };
    static constexpr Family kFamilies[] = {
        { 1, false, { 170, 605, 1600 }, { 7, -9, 1.5f }, {} }, // V8 (a racing exhaust has it right, and so has a four's without a turbo)
        { 4, false, { 230, 555, 1755 }, { 6, -9.5f, 5 }, { -4, -3.5f, 4.5f } }, // V10
        { 5, false, { 175, 585, 1765 }, { 7, -10, .5f }, { 0, -8, 3.5f } }, // V12
        { 7, false, { 110, 875, 2245 }, { 3.5f, -7, 4.5f }, { -2, -1, 3 } }, // flat six
        { 8, false, { 155, 435, 2920 }, { 7, -10, 4 }, { 2.5f, -10, 1.5f } }, // straight six
        { 8, true, { 160, 620, 1695 }, { 7, -10, -1.5f }, { 5, -5.5f, 6 } },
        { 9, true, { 200, 655, 2760 }, { 5.5f, -7.5f, 6.5f }, { 2.5f, -2.5f, 4.5f } }, // straight five (one car: three quarters of it)
        { 10, false, { 110, 545, 1695 }, { 4, -5.5f, 1.5f }, {} }, // straight four
        { 22, true, { 110, 710, 1595 }, { 7, -6, -2 }, { 5.5f, -3.5f, 5 } },
        { 11, true, { 230, 570, 2550 }, { 6, -6.5f, 6.5f }, { 2.5f, 0, 7 } }, // flat four
        { 12, false, { 125, 520, 1595 }, { -1.5f, -3.5f, 1 }, { -4.5f, -4, 4 } }, // two rotors (one car, too)
        { 12, true, { 110, 555, 1595 }, { 4.5f, -10, 1.5f }, { 6.5f, -3, 8 } },
        { 26, false, { 145, 495, 1860 }, { 2.5f, -8, 3 }, { -9, 0, 5.5f } }, // V6
        { 26, true, { 130, 670, 3110 }, { 3, -6.5f, 4 }, { -6, 1.5f, 2.5f } },
        { 106, false, { 165, 565, 1590 }, { 7, -9.5f, 1 }, { -.5f, -4, 3.5f } }, // the Viper's V10
    };
    struct FamilyTone
    {
        Pass bells[3][3]; // (each channel's three)
        std::optional<Pass> own[3]; // (and one of this engine's alone)
        float from, over; // (it comes in from these revs, over so many: under them there was nothing to go by)
        float amount = 0;
        float Run(float x, int channel)
        {
            double y = x;
            for (Pass& p : bells[channel])
                y = p.Run(y);
            if (own[channel])
                y = own[channel]->Run(y);
            return x + amount * (float(y) - x);
        }
    };
    std::optional<FamilyTone> family;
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

    template<class T> static void Balance(T& tone, float target, float* out, float* front, int frames)
    {
        if (!BodyOn())
            return;
        target = std::clamp(target, 0.0f, 1.0f);
        for (int i = 0; i < frames; i++, out += 2)
        {
            tone.amount += .001f * (target - tone.amount); // smooth over 21 ms, including gear changes
            out[0] = tone.Run(out[0], 0);
            out[1] = tone.Run(out[1], 1);
            front[i] = tone.Run(front[i], 2);
        }
    }

public:
    // The racing RB26 already has the desired balance. The 2JZ still rings with an open pipe, lower down, and wants body: as Gran Turismo 7's.
    void SetSixTone(std::string_view code, int stage)
    {
        six.reset();
        const bool rb = code == "RB26DETT";
        if ((!rb && code != "2JZ-GTE") || (rb && stage >= 3))
            return;
        const double open = stage / 3.0;
        const Pass note(Pass::Bell, rb ? 350 : 305 - 155 * open, rb ? 1.5 : 1.5 - .5 * open, rb ? 6 * (1 - open) : 6 - 2 * open);
        const Pass exhaust(Pass::Bell, rb ? 760 : 735 - 105 * open, 1.3, rb ? -14 * (1 - open) : -14 + 6 * open);
        const Pass engine(Pass::Bell, rb ? 760 : 735 - 105 * open, 1.3, rb ? -17 * (1 - open) : -11 - 2 * open);
        six = SixTone{ { note, note, note }, { exhaust, exhaust, engine }, float(1 - open) };
    }

    // turbo: as sold; stage: of the exhaust, 0 to 3; top: its rev limit
    void SetFamilyTone(int engine, bool turbo, std::string_view code, int stage, float top)
    {
        family.reset();
        if (code == "RB26DETT" || code == "2JZ-GTE") // (they have their own, above)
            return;
        for (const char* old : { "S20", "G7", "L24", "L28E", "3M", "XK", "Blue Flame 6", "M198" }) // (sixes of the fifties to the seventies: a new one's tone took the 240ZG further from its own)
            if (code == old)
                return;
        for (const Family& f : kFamilies)
            if (f.engine == engine && f.turbo == turbo)
            {
                const float open = float(std::clamp(stage, 0, 3)) / 3;
                const auto bell = [&](int i) {
                    static constexpr double q[3] = { 1, .9, .8 };
                    return Pass(Pass::Bell, f.hz[i], q[i], f.sold[i] + open * (f.racing[i] - f.sold[i]));
                };
                const Pass a = bell(0), b = bell(1), c = bell(2);
                family = FamilyTone{ { { a, b, c }, { a, b, c }, { a, b, c } }, {}, .35f * top, .25f * top };
                if (code == "S54B32" || code == "S54B32HP") // (the M3's rings higher than the others: its silencer takes that off)
                    for (auto& own : family->own)
                        own = Pass(Pass::Bell, 835, 1.4, -11.6 * (1 - open));
            }
    }

    // top: its rev limit
    void SetAirflow(int stage, float top)
    {
        airflow = Airflow{ 1 - std::clamp(stage, 0, 3) / 3.0f, .4f * top, .35f * top };
    }

    void Balance(float* out, float* front, int frames, float rpm)
    {
        if (six)
            Balance(*six, (rpm - 3000) / 2500, out, front, frames);
        else if (family)
            Balance(*family, (rpm - family->from) / family->over, out, front, frames);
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
