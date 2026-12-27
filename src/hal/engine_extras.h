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
struct Bangs { std::vector<float> small[5], big[4]; };
inline Bangs MakeBangs(EngineSpec spec)
{
    flushDenormals();
    spec.crackle = 0, spec.catalyst = 0;
    Engine e(spec);
    e.warmStart();
    for (int i = 0; i < int(spec.cyl.size()); i++)
        e.setFiring(i, false);
    Studio studio;
    studio.volume = 0.04, studio.levelControl = 0;
    Bangs all;
    float out[960];
    const auto render = [&](std::vector<float>* to, int blocks) {
        for (int b = 0; b < blocks; b++)
        {
            e.hold(60, 0, false, true, 0.01);
            studio.render(e, out, 480);
            for (int i = 0; to && i < 480; i++)
                to->push_back(0.5f * (out[i * 2] + out[i * 2 + 1]));
        }
    };
    render(nullptr, 40);
    const auto one = [&](std::vector<float>& s, double size, int blocks) {
        e.bang(size);
        render(&s, blocks);
        double best = 0; // to a loudness of 1 over its loudest 30 ms
        for (size_t at = 0; at + 1440 <= s.size(); at += 240)
        {
            double p = 0;
            for (size_t i = at; i < at + 1440; i++)
                p += s[i] * s[i];
            best = std::max(best, p / 1440);
        }
        const float k = best > 1e-14 && std::isfinite(best) ? float(1 / std::sqrt(best)) : 0;
        for (size_t i = 0; i < s.size(); i++)
            s[i] = k ? s[i] * k * std::min(1.0f, float(s.size() - i) / 2400) : 0;
    };
    for (auto& s : all.small)
        one(s, 0.2, 18);
    for (auto& s : all.big)
        one(s, 1, 36);
    return all;
}

class Extras
{
    struct Playing { const std::vector<float>* s = nullptr; double at = 0, step = 1; float loud = 0; } voices[10];
    Bangs bangs;
    std::future<Bangs> next;
    std::minstd_rand rng{ 7 };
    float crackle = 0, gasWas = 0, coast = 9, wait = 0, whistle = 0.35f;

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
    int pops = 0;
    void Set(const EngineSpec& spec, float crackles) // (the crackles' amount, as the sheet's or the engine's)
    {
        crackle = crackles;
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
        Play(big ? bangs.big[rng() % 4] : bangs.small[rng() % 5], big ? 1.3f + 0.9f * size : 0.7f + size, Rnd(0.9f, 1.12f));
        pops++;
    }
    // blower: the running engine's turbo, a value a frame. To out: a value a frame
    void Run(const std::vector<float>& blower, float blowLoud, float gas, float revs, float* out, int frames)
    {
        if (next.valid() && next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            for (Playing& p : voices)
                p.s = nullptr;
            bangs = next.get();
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
                Play(bangs.small[rng() % 5], Rnd(0.25f, 0.8f) * (0.5f + 0.5f * crackle), Rnd(0.85f, 1.3f)), pops++;
            wait = Rnd(0.03f, 0.13f) / (0.3f + 0.7f * fresh);
        }
        for (int i = 0; i < frames; i++)
        {
            // The whistle stays under the engine; off the throttle the valve is heard in full. Never louder than the engine.
            whistle += ((gas > 0.3f ? 0.35f : 1.0f) - whistle) * (1 / 960.0f);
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
