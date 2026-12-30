#pragma once
// The engine simulator (enginesim/) as the game's sound uses it: which engine and car it is, its sound at 48 kHz, its exhaust apart from what is heard
// of the engine itself, and what its turbo, blower and gearbox add. Include after engine_match.h and engine_tune.h.
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "hal/enginesim/blueprint.h"
#include "hal/enginesim/listen.h"
#include "hal/enginesim/tables.h"

namespace hal
{
inline const sim::CarFacts* CarFactsOf(std::string_view label)
{
    for (const sim::CarFacts& c : sim::kCarFacts)
        if (label == c.label)
            return &c;
    return nullptr;
}
inline const sim::EngineFacts* EngineFactsOf(std::string_view key)
{
    for (const sim::EngineFacts& f : sim::kEngineFacts)
        if (key == f.key)
            return &f;
    return nullptr;
}
// A car added to the game, or given another engine: the known engine most like it
inline sim::EngineFacts Like(const EngineChoice& c, std::string_view layout, double litres, bool turbo, bool blower)
{
    const auto shape = [](std::string_view l) -> std::pair<char, int> {
        const size_t digit = l.find_first_of("0123456789");
        const int n = digit == std::string_view::npos ? 4 : std::atoi(l.data() + digit);
        const char k = l.empty() ? 'I' : l[0];
        return { k == 'L' || k == '-' ? 'I' : k, n };
    };
    const auto is = shape(layout);
    const sim::EngineFacts* best = nullptr;
    double least = 1e9;
    for (const sim::EngineFacts& f : sim::kEngineFacts)
    {
        if (f.litres <= 0)
            continue;
        const auto has = shape(f.layout[0] == 'D' ? f.layout + 2 : f.layout);
        const bool raced = std::string_view(f.key).ends_with("@race");
        const double cost = (has.first != is.first ? 3 : 0) + (has.second != is.second ? 5 : 0) + 2 * std::abs(std::log(std::max(0.05, litres) / f.litres)) + (turbo != (f.air == 1 || f.air == 2 || f.air == 4)) + (blower != (f.air == 3)) + (raced != c.race ? 0.5 : 0);
        if (cost < least)
            least = cost, best = &f;
    }
    sim::EngineFacts f = *best;
    const double k = std::cbrt(litres / f.litres);
    f.litres = litres, f.bore *= k, f.stroke *= k, f.primaryWide *= k, f.pipe *= std::sqrt(k), f.plenum *= k * k * k;
    f.air = turbo ? (f.air == 2 ? 2 : 1) : blower ? 3 : 0;
    if ((turbo || blower) && f.boost <= 0)
        f.boost = 0.6;
    return f;
}

class SimVoice
{
    std::unique_ptr<sim::Engine> engine;
    std::unique_ptr<sim::Listener> ears;
    sim::Blueprint plan;
    double scale = 1, pops = 1;

public:
    const sim::Blueprint& Plan() const { return plan; }
    float Boost() const { return plan.turbo ? float(engine->Boost()) : 0.0f; } // 0 to 1: how far it has spooled up
    // parts: as fitted (EngineParts, before RaceExhaust and the like). Returns none if nothing burns in it
    static std::unique_ptr<SimVoice> Make(std::string_view label, const EngineChoice& c, std::string_view layout, double litres, bool turbo, bool blower, int idle, int top, int number)
    {
        const EngineParts fitted(number);
        const sim::CarFacts* car = CarFactsOf(label);
        const sim::EngineFacts* known = car ? EngineFactsOf(car->engine) : nullptr;
        if (known && known->litres <= 0)
            return nullptr;
        sim::EngineFacts facts;
        if (known && (litres <= 0 || std::abs(std::log(litres / known->litres)) < 0.13 || known->layout[0] == 'R'))
            facts = *known;
        else if (litres > 0.02)
            facts = Like(c, layout, litres, turbo, blower);
        else
            return nullptr;
        sim::Told told;
        told.idle = idle, told.top = top, told.race = c.race || c.open, told.tuner = c.tuned, told.seed = sim::SeedOf(label);
        auto v = std::make_unique<SimVoice>();
        sim::Parts parts{ fitted.exhaust, fitted.turbo, fitted.na, fitted.blower, fitted.extras };
        v->plan = sim::Draw(facts, car, told, parts);
        v->engine = std::make_unique<sim::Engine>(v->plan), v->ears = std::make_unique<sim::Listener>(v->plan);
        // One like it warms up, and says how loud it is under power
        parts.exhaust = 0;
        const sim::Blueprint sold = sim::Draw(facts, car, told, parts);
        v->ears->Balance(v->plan, fitted.exhaust > 0 ? &sold : nullptr);
        std::vector<float> out(480 * 2), front(480), wind(480);
        double sum = 0;
        for (int i = 0; i < 40; i++)
        {
            v->Run(0.8 * v->plan.top, 1, out.data(), front.data(), wind.data(), 480);
            for (int k = 0; i >= 15 && k < 480; k++)
                sum += 0.5 * (std::pow(out[size_t(k) * 2] + front[size_t(k)], 2) + std::pow(out[size_t(k) * 2 + 1] + front[size_t(k)], 2));
        }
        v->scale = 0.12 / std::max(1e-9, std::sqrt(sum / (25 * 480)));
        // ... and how loud what goes off in its pipes is: on a long exhaust 10 dB less than on a short one
        double loudest = 0;
        for (int i = 0; i < 40; i++)
        {
            if (i >= 16 && i % 6 == 4)
                v->engine->Bang(0.5, 0.0003);
            v->Run(0.65 * v->plan.top, i < 2 ? 1 : 0, out.data(), front.data(), wind.data(), 480);
            sum = 0;
            for (int k = 0; i >= 20 && k < 480; k++)
                sum += 0.5 * (std::pow(out[size_t(k) * 2], 2) + std::pow(out[size_t(k) * 2 + 1], 2));
            loudest = std::max(loudest, sum / 480);
        }
        v->pops = std::clamp(0.5 * 0.12 / std::max(1e-3, std::sqrt(loudest)), 0.05, 3.0); // (1: as loud as the engine under power, for 10 ms)
        v->engine = std::make_unique<sim::Engine>(v->plan);
        for (int i = 0; i < 25; i++) // (cold, and as if it had just been started: a quarter of a second to settle)
            v->Run(v->plan.idle, 0, out.data(), front.data(), wind.data(), 480);
        return v;
    }
    void Shift() { engine->Shift(); }
    // Something goes off in its exhaust. 1: as loud as the engine under power
    void Bang(double size, double lasts, double in = 0) { engine->Bang(size * pops, lasts, in); }
    void Near(double to) { ears->Near(to); } // 1: the eye is on the car
    // out: the exhaust, two sides; front: the engine and its intake; wind: the turbo's or the blower's own, 1: as loud as the engine under power
    void Run(double rpm, double gas, float* out, float* front, float* wind, int frames)
    {
        engine->Hold(rpm, gas, double(frames) / 48000);
        for (int i = 0; i < frames; i++)
        {
            const sim::Heard48 h = ears->Next(*engine);
            out[i * 2] = float(h.left * scale), out[i * 2 + 1] = float(h.right * scale), front[i] = float(h.front * scale), wind[i] = float(h.wind);
        }
    }
};
}
