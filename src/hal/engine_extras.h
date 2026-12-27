#pragma once
// What is heard over a simulated engine: the bangs and crackles in its exhaust, the turbo's whistle, blow-off valve and flutter.
// They are Firing Order's: the bangs are lit in the car's own exhaust pipes with the engine all but still, ahead of time, and the
// turbo is the running engine's. Kept apart from the engine, because that is held to the loudness of GT4's, which falls by 10 to
// 20 dB off the throttle, just when these are heard. Their loudness here: 1 is the engine's under power. Include after firing-order.cpp.
#include <atomic>
#include <cmath>
#include <future>
#include <random>
#include <vector>

namespace hal
{
struct Bangs { std::vector<float> small[8], big[6], valve[3]; };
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
        for (int kind = 1; kind <= 2; kind++) // the blow-off valve, and the flutter without one: let go at full boost
        {
            spec.whistle = 0, spec.bov = kind == 1 ? Valve::BlowOff : Valve::Flutter;
            Engine e(spec);
            e.warmStart();
            std::vector<float> steps, &to = all.valve[kind];
            e.blowerTo = &steps, e.surgeTone = 0;
            double a, b, c, d;
            for (int i = 0; i < 260; i++) // (10 ms each)
            {
                e.hold(spec.redline * 0.8, i < 160 ? 1 : 0, false, true, 0.01);
                if (i == 160)
                    steps.clear();
                for (int k = 0; k < 960; k++)
                    e.step(a, b, c, d);
            }
            for (size_t i = 0; i + 1 < steps.size(); i += 2)
                to.push_back(0.5f * (steps[i] + steps[i + 1]));
            // Firing Order's is a hiss, most of it over 3 kHz, and rings like tin. Air let out of a pipe is duller: the flutter
            // is puffs of it, with the intake's own hollow note under them.
            const auto dull = [&to](double hz) {
                const float a = float(1 - std::exp(-6.2832 * hz / 48000));
                float y = 0;
                for (float& x : to)
                    y += a * (x - y), x = y;
            };
            if (kind == 2)
            {
                const double w = 6.2832 * 520 / 48000, al = std::sin(w) / (2 * 0.9), a0 = 1 + al;
                const float b0 = float(al / a0), a1 = float(-2 * std::cos(w) / a0), a2 = float((1 - al) / a0);
                float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
                for (float& x : to)
                {
                    const float y = b0 * (x - x2) - a1 * y1 - a2 * y2;
                    x2 = x1, x1 = x, y2 = y1, y1 = y;
                    x += 2 * y;
                }
                dull(1400), dull(2000), dull(3200);
            }
            else
                dull(2600), dull(4500);
            finish(to, 2400, 200);
        }
    return all;
}

class Extras
{
    struct Playing { const std::vector<float>* s = nullptr; double at = 0, step = 1; float loud = 0; } voices[10];
    Bangs bangs;
    std::future<Bangs> next;
    std::minstd_rand rng{ 7 };
    float crackle = 0, gasWas = 0, coast = 9, wait = 0, whistle = 0.35f, charge = 0, most = 0, rest = 0;
    int kind = 0, gear = 0;

    float Rnd(float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; }
    void Play(const std::vector<float>& s, float loud, double step)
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
        *v = { &s, 0, step, loud };
    }

public:
    int pops = 0, blows = 0;
    // Takes the crackles and the valve over from the engine
    void Set(EngineSpec& engine)
    {
        crackle = float(engine.crackle), kind = engine.blown == Blown::Turbo ? int(engine.bov) : 0;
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
        Play(big ? bangs.big[rng() % 6] : bangs.small[rng() % 8], big ? 1.5f + 0.9f * size : 1.2f + size, Rnd(0.9f, 1.12f));
        pops++;
    }
    // blower: the running engine's turbo, a value a frame. To out: a value a frame
    void Run(const std::vector<float>& blower, float blowLoud, float gas, float revs, int inGear, float* out, int frames)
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
            Play(bangs.valve[kind], (kind == 2 ? 1.15f : 1.0f) * (0.7f + 1.1f * charge), Rnd(0.94f, 1.06f)), blows++, rest = 0.5f, most = gas, charge *= 0.35f;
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
                Play(bangs.small[rng() % 8], Rnd(0.45f, 1.3f) * (0.5f + 0.5f * crackle), Rnd(0.8f, 1.25f)), pops++;
            wait = Rnd(0.03f, 0.13f) / (0.3f + 0.7f * fresh);
        }
        for (int i = 0; i < frames; i++)
        {
            // The whistle stays under the engine, and goes as the throttle shuts: alone it is a bare tone
            whistle += ((gas > 0.3f ? 0.35f : 0.06f) - whistle) * (1 / 4800.0f);
            out[i] = i < int(blower.size()) ? std::tanh(blower[i] * blowLoud * whistle) : 0;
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
                out[i] += ((*p.s)[at] + ((*p.s)[at + 1] - (*p.s)[at]) * f) * p.loud;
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
