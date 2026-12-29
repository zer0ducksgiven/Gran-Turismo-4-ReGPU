#pragma once
// What is heard over a simulated engine: the bangs and crackles in its exhaust, the turbo's whistle, blow-off valve and flutter.
// The bangs are lit in Firing Order's exhaust pipes, the car's own, with the engine all but still, ahead of time; the whistle is
// the running engine's; the valve and the flutter are made here. Kept apart from the engine, because that is held
// to the loudness of GT4's, which falls by 10 to 20 dB off the throttle, just when these are heard. Their loudness here: 1 is
// the engine's under power. Include after firing-order.cpp.
#include <atomic>
#include <cmath>
#include <future>
#include <random>
#include <vector>

namespace hal
{
struct Bangs { std::vector<float> small[8], big[6], valve[6][3]; }; // (valve: 1 the blow-off, 2 on: hal::Flutter)
enum Flutter { kSoft = 2, kDeep, kPigeon, kFactory };

// The air let go as the throttle shuts. Firing Order's is a hiss chopped hard 27 times a second, and sounds like a turbo that
// has let go. These go by recordings of road cars': the levels by third octaves from 500 Hz, and how they swell and fade.
// A blow-off is one long soft rush. A flutter is puffs, 13 a second and slowing, soft at both ends and never quite apart: the
// soft one is all air, the deep one (Skylines' RB engines) has a note in it that slides down from 750 to 400 Hz, and the
// pigeon's is that note and little else, at 8 a second, with a roll in its throat. A factory's valve lets go back into the intake,
// under the bonnet: a short dull puff, gone in a quarter of a second.
inline std::vector<float> Air(int kind, std::minstd_rand& rng)
{
    const bool factory = kind == kFactory, flutter = kind >= kSoft && !factory, pigeon = kind == kPigeon;
    constexpr int kBands = 14;
    static constexpr float kHz[kBands] = { 560, 720, 900, 1140, 1440, 1790, 2240, 2830, 3580, 4470, 5700, 7200, 8900, 11400 };
    static constexpr float kPuff[kBands] = { -3, 0, 0, 0, 0, 0, -2, -6, -8, -11, -14, -17, -20, -26 };
    static constexpr float kLow[kBands] = { 0, 0, -4, -5, -6, -7, -9, -11, -12, -14, -17, -20, -23, -29 };
    static constexpr float kCoo[kBands] = { -3, -3, -8, -13, -17, -21, -25, -29, -33, -36, -40, -44, -48, -54 };
    static constexpr float kRush[kBands] = { -4, -2, -2, -1, 0, 0, 0, 0, 1, 0, -4, -7, -9, -13 };
    static constexpr float kBox[kBands] = { 0, 0, -1, -2, -4, -6, -9, -13, -17, -21, -26, -31, -36, -42 };
    const auto rnd = [&](float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; };
    const float* const levels = factory ? kBox : kind == kDeep ? kLow : pigeon ? kCoo : flutter ? kPuff : kRush;
    const int n = int(48000 * (pigeon ? 1.15f : flutter ? 1.0f : factory ? 0.4f : 0.95f));
    std::vector<float> swell(size_t(n), 0.0f), out(size_t(n), 0.0f);
    if (flutter)
    {
        double at = 0;
        for (int k = 0; at < n; k++)
        {
            const float t = float(at) / 48000, every = 48000 / (pigeon ? 8.8f - 1.6f * t : 13.5f - 3.0f * t) * rnd(0.94f, 1.06f), rise = every * (pigeon ? 0.42f : 0.34f);
            const float top = std::exp(-t / (pigeon ? 0.65f : 0.5f)) * rnd(0.88f, 1.0f), low = pigeon ? 0.16f : 0.24f;
            for (int i = 0; i < int(every) && int(at) + i < n; i++)
            {
                const float x = float(i) < rise ? 0.5f - 0.5f * std::cos(3.14159f * float(i) / rise) : 0.5f + 0.5f * std::cos(3.14159f * (float(i) - rise) / (every - rise));
                swell[size_t(at) + size_t(i)] = top * (low * (k || float(i) > rise ? 1.0f : float(i) / rise) + (1 - low) * x);
            }
            at += int(every);
        }
    }
    else
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / 48000;
            swell[size_t(i)] = (t < 0.045f ? 0.5f - 0.5f * std::cos(3.14159f * t / 0.045f) : 1.0f) * std::exp(-std::max(0.0f, t - (factory ? 0.06f : 0.10f)) / (factory ? 0.06f : 0.30f));
        }
    for (int b = 0; b < kBands; b++)
    {
        const float w = 6.28318f * kHz[b] / 48000, al = std::sin(w) / (2 * 3.2f), a0 = 1 + al, b0 = al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
        const float level = std::pow(10.0f, levels[b] / 20) / std::sqrt(kHz[b]);
        const float sharp = flutter ? 1 + 0.05f * float(b) : 1; // (the highs of a puff go first)
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (int i = -4800; i < n; i++)
        {
            const float x = rnd(-1, 1) + rnd(-1, 1), y = b0 * (x - x2) - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            if (i >= 0)
                out[size_t(i)] += y * level * std::pow(swell[size_t(i)], sharp);
        }
    }
    if (kind == kDeep || pigeon)
    {
        // The note. A pure one would ring like metal: this one wavers, and is as much breath as tone
        double air = 0, note = 0;
        for (const float x : out)
            air += x * x;
        std::vector<float> tone(size_t(n), 0.0f);
        const float from = pigeon ? 720.0f : 740.0f, to = pigeon ? 440.0f : 390.0f;
        float phase = 0, drift = 0, breath = 0, slow = 0;
        for (int i = 0; i < n; i++)
        {
            const float t = float(i) / 48000, s = swell[size_t(i)];
            drift += (rnd(-1, 1) - drift) * 0.004f, breath += (rnd(-1, 1) - breath) * 0.02f, slow += (s - slow) * 0.002f;
            const float hz = (to + (from - to) * std::exp(-t / 0.4f)) * (0.95f + 0.1f * slow * std::exp(t / 0.65f)) * (1 + 0.5f * drift);
            phase += 6.28318f * hz / 48000;
            if (phase > 6.28318f)
                phase -= 6.28318f;
            const float roll = pigeon ? 1 - 0.28f * (0.5f + 0.5f * std::sin(6.28318f * 27 * t)) : 1;
            const float x = (std::sin(phase) + 0.2f * std::sin(2 * phase) + 0.06f * std::sin(3 * phase)) * s * roll * (1 + 3.0f * breath);
            tone[size_t(i)] = x, note += x * x;
        }
        const float k = float(std::sqrt(air / (note + 1e-12))) * (pigeon ? 1.5f : 0.8f);
        for (int i = 0; i < n; i++)
            out[size_t(i)] += k * tone[size_t(i)];
    }
    return out;
}

inline Bangs MakeBangs(EngineSpec spec)
{
    flushDenormals();
    spec.crackle = 0, spec.catalyst = 0;
    Bangs all;
    std::minstd_rand rng{ 11 };
    const auto rnd = [&](double a, double b) { return a + (b - a) * double(rng() % 10000) / 9999; };
    // Without what is felt more than heard (a pop is mostly that), and to a loudness of 1 over its loudest part
    const auto finish = [](std::vector<float>& s, int part, double hz) {
        for (int pass = 0; pass < 2; pass++)
        {
            const float a = float(std::exp(-6.2832 * hz / 48000));
            float x1 = 0, y = 0;
            for (float& x : s)
                y = a * (y + x - x1), x1 = x, x = y;
        }
        double best = 0;
        for (size_t at = 0; at + size_t(part) <= s.size(); at += 240)
        {
            double p = 0;
            for (size_t i = at; i < at + size_t(part); i++)
                p += s[i] * s[i];
            best = std::max(best, p / part);
        }
        const float k = best > 1e-14 && std::isfinite(best) ? float(1 / std::sqrt(best)) : 0;
        for (size_t i = 0; i < s.size(); i++)
            s[i] = k ? s[i] * k * std::min(1.0f, float(s.size() - i) / 2400) : 0;
    };
    {
        Engine e(spec);
        e.warmStart();
        for (int i = 0; i < int(spec.cyl.size()); i++)
            e.setFiring(i, false);
        Studio studio;
        studio.volume = 0.04, studio.levelControl = 0;
        float out[96];
        const auto render = [&](std::vector<float>* to, int ms) {
            for (int b = 0; b < ms; b++)
            {
                e.hold(60, 0, false, true, 0.01);
                studio.render(e, out, 48);
                for (int i = 0; to && i < 48; i++)
                    to->push_back(0.5f * (out[i * 2] + out[i * 2 + 1]));
            }
        };
        render(nullptr, 400);
        // A crackle: one to three pockets close together. A bang: a hard one, and a tail of others tearing after it.
        for (auto& s : all.small)
        {
            for (int k = 1 + int(rng() % 3); k > 0; k--)
                e.bang(rnd(0.3, 0.8), rnd(0.00012, 0.0004)), render(&s, 2 + int(rng() % 9));
            render(&s, 110), finish(s, 960, 110);
        }
        for (auto& s : all.big)
        {
            e.bang(1, rnd(0.0003, 0.0007)), render(&s, 3 + int(rng() % 4));
            for (int k = 4 + int(rng() % 5), n = 0; n < k; n++)
                e.bang(rnd(0.35, 0.95) * (1 - 0.6 * n / k), rnd(0.00012, 0.0005)), render(&s, 3 + int(rng() % 11));
            render(&s, 220), finish(s, 1920, 90);
        }
    }
    if (spec.blown == Blown::Turbo)
        for (int kind = 1; kind <= kFactory; kind++)
            for (auto& to : all.valve[kind])
                to = Air(kind, rng), finish(to, 2400, 200);
    return all;
}

class Extras
{
    struct Playing { const std::vector<float>* s = nullptr; double at = 0, step = 1; float loud = 0; bool valve = false; } voices[10];
    Bangs bangs;
    std::future<Bangs> next;
    std::minstd_rand rng{ 7 };
    float crackle = 0, gasWas = 0, coast = 9, wait = 0, whistle = 0.35f, charge = 0, most = 0, rest = 0;
    int kind = 0, gear = 0;

    float Rnd(float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; }
    void Play(const std::vector<float>& s, float loud, double step, bool valve = false)
    {
        if (s.empty())
            return;
        Playing* v = &voices[0];
        for (Playing& p : voices)
            if (!p.s)
            {
                v = &p;
                break;
            }
            else if (p.at > v->at)
                v = &p;
        *v = { &s, 0, step, loud, valve };
    }

public:
    int pops = 0, blows = 0;
    // Takes the crackles and the valve over from the engine
    // flutter: how its turbo does; kFactory: it does not
    void Set(EngineSpec& engine, int flutter)
    {
        crackle = float(engine.crackle), kind = engine.blown != Blown::Turbo || engine.bov == Valve::None ? 0 : flutter == kFactory ? kFactory : engine.bov == Valve::Flutter ? flutter : int(engine.bov);
        const EngineSpec spec = engine;
        engine.crackle = 0, engine.bov = Valve::None;
        if (next.valid())
            next.wait();
        next = std::async(std::launch::async, [spec] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            Bangs b = MakeBangs(spec);
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
            return b;
        });
    }
    void Bang(float size) // for a flash of the game's
    {
        const bool big = size > 0.5f;
        Play(big ? bangs.big[rng() % 6] : bangs.small[rng() % 8], big ? 1.0f + 0.6f * size : 0.85f + 0.7f * size, Rnd(0.9f, 1.12f));
        pops++;
    }
    // blower: the running engine's turbo, a value a frame. To out, a value a frame, the turbo; to pipe
    // the bangs
    void Run(const std::vector<float>& blower, float blowLoud, float gas, float revs, int inGear, float* out, float* pipe, float* valve, int frames)
    {
        if (next.valid() && next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            for (Playing& p : voices)
                p.s = nullptr;
            bangs = next.get();
        }
        // The valve: the boost has nowhere to go when the throttle shuts, however gently, and at a change up
        const float boost = gas * std::min(1.0f, revs * 1.6f);
        charge += (boost - charge) * std::min(1.0f, float(frames) / 48000 / (boost > charge ? 0.35f : 0.5f));
        most = std::max(gas, most - float(frames) / 48000 / 0.6f), rest -= float(frames) / 48000;
        const bool up = inGear > gear && gear > 0;
        gear = inGear;
        if (kind && rest <= 0 && charge > 0.3f && (most - gas > 0.35f || (up && gas > 0.5f)))
        {
            const float loud = kind == kFactory ? 0.07f + 0.17f * charge : 0.22f + 0.36f * charge; // (heard, and under the exhaust)
            if (kind == kFactory)
                Play(bangs.valve[kFactory][rng() % 3], loud, Rnd(0.92f, 1.08f), true);
            else
                Play(bangs.valve[1][rng() % 3], kind >= kSoft ? (kind == kPigeon ? 0.3f : 0.5f) * loud : loud, Rnd(0.95f, 1.05f), true); // (a flutter begins with a rush too)
            if (kind >= kSoft && kind != kFactory)
                Play(bangs.valve[kind][rng() % 3], 0.85f * loud, Rnd(0.95f, 1.05f), true);
            blows++, rest = 0.6f, most = gas, charge *= 0.35f;
        }
        // Off the throttle with the revs up it crackles for a second or so, less and less
        if (gasWas > 0.5f && gas < 0.15f && revs > 0.5f)
            coast = 0, wait = Rnd(0.03f, 0.15f);
        if (gas < 0.15f || gasWas - gas > 0)
            gasWas += (gas - gasWas) * std::min(1.0f, float(frames) / 48000 / 0.1f);
        else
            gasWas = gas;
        const float dt = float(frames) / 48000;
        coast += dt, wait -= dt;
        if (gas < 0.15f && coast < 1.6f && revs > 0.35f && wait <= 0 && crackle > 0.02f)
        {
            const float fresh = 1 - coast / 1.6f;
            if (Rnd(0, 1) < crackle * (0.35f + 0.5f * fresh))
                Play(bangs.small[rng() % 8], Rnd(0.35f, 0.95f) * (0.5f + 0.5f * crackle), Rnd(0.8f, 1.25f)), pops++;
            wait = Rnd(0.03f, 0.13f) / (0.3f + 0.7f * fresh);
        }
        for (int i = 0; i < frames; i++)
        {
            // The whistle stays under the engine, and goes as the throttle shuts: alone it is a bare tone
            whistle += ((gas > 0.3f ? 0.35f : 0.06f) - whistle) * (1 / 4800.0f);
            out[i] = i < int(blower.size()) ? std::tanh(blower[i] * blowLoud * whistle) : 0, pipe[i] = valve[i] = 0;
        }
        for (Playing& p : voices)
            for (int i = 0; p.s && i < frames; i++, p.at += p.step)
            {
                const size_t at = size_t(p.at);
                if (at + 1 >= p.s->size())
                {
                    p.s = nullptr;
                    break;
                }
                const float f = float(p.at - double(at));
                (p.valve ? valve : pipe)[i] += ((*p.s)[at] + ((*p.s)[at + 1] - (*p.s)[at]) * f) * p.loud;
            }
    }
};
// The turbo's sound, split from the engine by Engine::blowerTo, at a value a frame
inline std::vector<float> Frames(std::vector<float>& steps, int frames)
{
    std::vector<float> r(size_t(frames), 0.0f);
    const size_t per = steps.size() / size_t(frames);
    for (size_t i = 0; per && i < size_t(frames); i++)
    {
        for (size_t k = 0; k < per; k++)
            r[i] += steps[i * per + k] / float(per);
        if (!std::isfinite(r[i]))
            r[i] = 0;
    }
    steps.clear();
    return r;
}
}
