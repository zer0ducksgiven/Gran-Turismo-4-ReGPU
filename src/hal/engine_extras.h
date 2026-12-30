#pragma once
// What is heard over a simulated engine: the bangs and crackles in its exhaust, the turbo's whistle, blow-off valve and flutter.
// The bangs are lit in the simulated exhaust: the simulator's in the running engine's, and Firing Order's with the engine all but still, ahead of time; the whistle is
// the running engine's; the valve and the flutter are made here. Kept apart from the engine, because that is held
// to the loudness of GT4's, which falls by 10 to 20 dB off the throttle, just when these are heard. Their loudness here: 1 is
// the engine's under power. Include after firing-order.cpp.
#include <atomic>
#include <cmath>
#include <future>
#include <memory>
#include <optional>
#include <random>
#include <vector>

#include "hal/engine_air.h"
#include "hal/enginesim/listen.h"

namespace hal
{
struct Bangs { std::vector<float> small[8], big[6], rush[8], flutter[kVariations]; }; // (flutter: the factory valve too)

// valve: 0 none, 1 a blow-off, a Flutter
inline Bangs MakeBangs(EngineSpec spec, int valve, const sim::Blueprint* plan = nullptr)
{
    flushDenormals();
    spec.crackle = 0, spec.catalyst = 0;
    Bangs all;
    std::minstd_rand rng{ 11 };
    const auto rnd = [&](double a, double b) { return a + (b - a) * double(rng() % 10000) / 9999; };
    if (!plan) // (the simulator's are lit in the running engine: Extras::Lit)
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
            render(&s, 110), Level(s, 960, 110);
        }
        for (auto& s : all.big)
        {
            e.bang(1, rnd(0.0003, 0.0007)), render(&s, 3 + int(rng() % 4));
            for (int k = 4 + int(rng() % 5), n = 0; n < k; n++)
                e.bang(rnd(0.35, 0.95) * (1 - 0.6 * n / k), rnd(0.00012, 0.0005)), render(&s, 3 + int(rng() % 11));
            render(&s, 220), Level(s, 1920, 90);
        }
    }
    if (valve && valve != kFactory)
        for (auto& to : all.rush)
            to = Air(1, 0, rng), Level(to, 2400, 200);
    if (valve > 1)
        for (int i = 0; i < kVariations; i++)
            all.flutter[i] = Air(valve, i, rng), Level(all.flutter[i], 2400, 200);
    return all;
}

class Extras
{
public:
    struct Pocket { float size, lasts; }; // of what didn't burn: 1 is as loud as the engine under power; seconds

private:
    struct Playing { const std::vector<float>* s = nullptr; double at = 0, step = 1; float loud = 0; bool valve = false; } voices[10];
    Bangs bangs;
    std::future<Bangs> next;
    std::minstd_rand rng{ 7 };
    float crackle = 0, gasWas = 0, coast = 9, wait = 0, whistle = 0.35f, charge = 0, most = 0, rest = 0;
    float soft = 1; // how loud its bangs and crackles are
    bool live = false; // they are lit in the running engine's own pipes, not played over it
    std::vector<std::pair<float, Pocket>> lit; // in how many seconds, and what

    // 1: a hard one. A crackle is one to three pockets close together; a bang a hard one, and a tail of others tearing after it
    void Pop(bool big, float loud, double step)
    {
        pops++;
        if (!live)
            return Play(big ? bangs.big[rng() % 6] : bangs.small[rng() % 8], loud, step);
        float in = 0;
        if (big)
            lit.push_back({ in, { loud, Rnd(0.0003f, 0.0007f) } });
        for (int k = big ? 4 + int(rng() % 5) : 1 + int(rng() % 3), n = 0; n < k; n++)
        {
            in += big || n ? Rnd(0.002f, 0.014f) : 0;
            lit.push_back({ in, { loud * Rnd(0.35f, 0.95f) * (big ? 1 - 0.6f * float(n) / float(k) : 1), Rnd(0.00012f, 0.0005f) } });
        }
    }
    int kind = 0, gear = 0, last = 0;
    bool ready = false; // what it plays is this engine's

    float Rnd(float a, float b) { return a + (b - a) * float(rng() % 10000) / 9999; }
    void Play(const std::vector<float>& s, float loud, double step, bool valve = false)
    {
        if (s.empty() || !ready)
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
    // What is to go off in the running engine's exhaust within these frames
    template <class F> void Lit(int frames, F light)
    {
        for (auto& [in, what] : lit)
            if ((in -= float(frames) / 48000) <= 0)
                light(what);
        std::erase_if(lit, [](const auto& x) { return x.first <= 0; });
    }
    // Takes the crackles and the valve over from the engine
    // flutter: how its turbo does; kFactory: it does not
    int ValveKind() const { return kind; } // 0 none, 1 a blow-off, a Flutter
    // silenced: its exhaust is as sold, and what crackles in it is heard through the silencer
    void Set(EngineSpec& engine, int flutter, bool silenced = false, const sim::Blueprint* plan = nullptr)
    {
        soft = silenced ? 0.3f : 1;
        crackle = float(engine.crackle), kind = engine.blown != Blown::Turbo || engine.bov == Valve::None ? 0 : flutter == kFactory ? kFactory : engine.bov == Valve::Flutter ? flutter : int(engine.bov);
        // (none of the last one's: neither what is still sounding nor what was made for it)
        for (Playing& p : voices)
            p = {};
        live = plan != nullptr, lit.clear();
        ready = false, charge = most = rest = gasWas = wait = 0, coast = 9, gear = 0;
        const EngineSpec spec = engine;
        engine.crackle = 0, engine.bov = Valve::None;
        if (next.valid())
            next.wait();
        next = std::async(std::launch::async, [spec, valve = kind, own = plan ? std::optional(*plan) : std::nullopt] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            Bangs b = MakeBangs(spec, valve, own ? &*own : nullptr);
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
            return b;
        });
    }
    void Bang(float size) // for a flash of the game's
    {
        const bool big = size > 0.5f;
        Pop(big, soft * (big ? 1.0f + 0.6f * size : 0.85f + 0.7f * size), Rnd(0.9f, 1.12f));
    }
    // spun: how far the turbo has spooled up, 0 to 1, if that is known. blower: the running engine's turbo, a value a frame. To out, a value a frame, the turbo; to pipe
    // the bangs
    void Run(const std::vector<float>& blower, float blowLoud, float gas, float revs, int inGear, float* out, float* pipe, float* valve, int frames, float spun = -1)
    {
        if (next.valid() && next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            for (Playing& p : voices)
                p.s = nullptr;
            bangs = next.get(), ready = true;
        }
        // The valve: the boost has nowhere to go when the throttle shuts, however gently, and at a change up
        const float boost = gas * std::min(1.0f, revs * 1.6f);
        charge += (boost - charge) * std::min(1.0f, float(frames) / 48000 / (boost > charge ? 0.35f : 0.5f));
        if (spun >= 0 && rest <= 0) // (the simulator knows)
            charge = spun;
        most = std::max(gas, most - float(frames) / 48000 / 0.6f), rest -= float(frames) / 48000;
        const bool up = inGear > gear && gear > 0;
        gear = inGear;
        if (kind && rest <= 0 && charge > 0.3f && (most - gas > 0.35f || (up && gas > 0.5f)))
        {
            const float loud = kind == kFactory ? 0.07f + 0.17f * charge : 0.22f + 0.36f * charge; // (heard, and under the exhaust)
            last = (last + 1 + int(rng() % (kVariations - 1))) % kVariations; // (never the same one twice running)
            if (kind == kFactory)
                Play(bangs.flutter[last], loud, Rnd(0.92f, 1.08f), true);
            else
                Play(bangs.rush[rng() % 8], RushOf(kind) * loud * Rnd(0.8f, 1.15f), Rnd(0.86f, 1.14f), true);
            if (kind >= kSoft && kind != kFactory)
                Play(bangs.flutter[last], 0.85f * loud, Rnd(0.96f, 1.04f), true);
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
                Pop(false, soft * Rnd(0.35f, 0.95f) * (0.5f + 0.5f * crackle), Rnd(0.8f, 1.25f));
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
