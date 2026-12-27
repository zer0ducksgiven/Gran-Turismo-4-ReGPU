// The simulated engine (gt4.ini engine_synth, off): the player's car heard through Firing Order (third_party/firing-order,
// MIT), an engine simulated as it runs, in place of GT4's recorded loops. Cars it has no like engine for keep GT4's.
//
// How loud it is, is GT4's business: the mixer (spu2.cpp) takes the car's own engine voices out of the mix and hands them
// here, as they would have been heard. The simulated engine is held to their loudness and side, moment by moment, so the
// view, distance, options, pauses and fades all go for it too. Peaks over a ceiling turn it down for a moment; the wave is
// never squashed (Firing Order's own output stage does that, so it is run far below where it starts).
//
// The simulation runs on a thread of its own, a little ahead. Should it fall behind, GT4's engine is faded back in.
#define NOMINMAX
#include <windows.h>
#undef near
#undef far

#define FIRING_ORDER_NO_APP
#include "../../third_party/firing-order/firing-order.cpp"

#include <thread>

#include "hal/game_abi.h"
#include "hal/spu2.h"
#include "hal/vspec_engines.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
// Firing Order's engines (from 1, as its --list has them) for GT4's, by the maker's name for the engine (vspec_engines.h)
struct Match
{
    int engine;
    const char* codes; // with a | between
};
constexpr Match kMatches[] = {
    { 1, "L48|L46|DZ 302|Chevrolet 327|LS6|LT1|LT4|L98|426 Hemi|440 Magnum|440 Six Pack|Chrysler 440 RB|390 FE|427 FE|289 HiPo K-code|302 Windsor|Pontiac 389" },
    { 8, "RB26DETT|RB-X GT2|2JZ-GTE" },
    { 11, "EJ20|EJ207|EJ208|EJ20G|EJ20K|EJ20R|EJ20Y|EJ22G" },
    { 12, "13B-REW|13B-T|13B-MSP" },
    { 24, "R26B" },
    { 26, "VQ35DE" },
};

bool Has(std::string_view list, std::string_view word, char between)
{
    for (size_t at = 0; at <= list.size();)
    {
        const size_t end = std::min(list.find(between, at), list.size());
        if (list.substr(at, end - at) == word)
            return true;
        at = end + 1;
    }
    return false;
}
int EngineFor(std::string_view car)
{
    for (const CarEngine& e : kEngines)
        if (Has(e.cars, car, ' '))
            for (const Match& m : kMatches)
                if (Has(m.codes, e.code, '|'))
                    return m.engine;
    return 0;
}

// What the game says of the car, once a frame
struct Car
{
    float rpm = 0, throttle = 0;
    int gear = 0, engine = 0, idle = 0, top = 0;
};
std::mutex g_m;
Car g_car;
std::atomic<int64_t> g_told{ 0 }; // when, ms

int64_t Now()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
bool Live() { return Now() - g_told.load() < 250; }

// The sound ready to be played
constexpr uint32_t kRing = 8192, kAhead = 1440, kBlock = 240; // frames; 30 ms ahead
float g_ring[kRing * 2];
std::atomic<uint32_t> g_wrote{ 0 }, g_read{ 0 };
std::atomic<bool> g_ready{ false }; // it is this car's
std::atomic<int> g_slow{ 0 };       // the slowest block, us
std::atomic<float> g_raw{ 0 };      // the highest peak out of Firing Order: from 0.6 on its own stage squashes

void Work()
{
    SetThreadDescription(GetCurrentThread(), L"gt4 engine sound");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    flushDenormals();
    const std::vector<EngineSpec> specs = makeEngines();
    std::unique_ptr<Engine> engine;
    std::unique_ptr<Studio> studio;
    Car made;
    int gear = 0;
    for (;;)
    {
        if (!Live())
        {
            g_ready = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }
        Car car;
        {
            std::lock_guard lock(g_m);
            car = g_car;
        }
        if (!engine || car.engine != made.engine || car.idle != made.idle || car.top != made.top)
        {
            g_ready = false;
            const int64_t t0 = Now();
            EngineSpec spec = specs.at(size_t(car.engine) - 1);
            spec.idle = car.idle, spec.redline = car.top;
            engine = std::make_unique<Engine>(spec);
            engine->warmStart();
            studio = std::make_unique<Studio>();
            studio->volume = 0.04, studio->levelControl = 0; // (clean, and as loud as the engine is: the level is made below)
            made = car, gear = car.gear;
            Log("engine synth: %s, idle %d, top %d rpm, made in %d ms", spec.name.c_str(), car.idle, car.top, int(Now() - t0));
        }
        if (g_wrote.load() - g_read.load() >= kAhead)
        {
            g_ready = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        if (car.gear != gear)
            gear = car.gear, engine->click();
        engine->hold(car.rpm, car.throttle, false, true, 1.0 / 60);
        float out[kBlock * 2];
        const auto t0 = std::chrono::steady_clock::now();
        studio->render(*engine, out, int(kBlock));
        const int us = int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
        if (us > g_slow)
            g_slow = us;
        for (const float x : out)
            if (std::abs(x) > g_raw)
                g_raw = std::abs(x);
        const uint32_t at = g_wrote.load();
        for (uint32_t i = 0; i < kBlock * 2; i++)
            g_ring[(at * 2 + i) & (kRing * 2 - 1)] = out[i] * 32768;
        g_wrote = at + kBlock;
    }
}

// Loudness as it is heard: ITU-R BS.1770's weighting at 48 kHz, so an engine with more bass is not taken for a louder one
struct Heard
{
    float a[2]{}, b[2]{};
    float Run(float x)
    {
        float y = 1.53512486f * x + a[0];
        a[0] = -2.69169619f * x + 1.69065929f * y + a[1], a[1] = 1.19839281f * x - 0.73248077f * y;
        const float z = y + b[0];
        b[0] = -2 * y + 1.99004745f * z + b[1], b[1] = y - 0.99007225f * z;
        return z;
    }
};

// The mixer's: l and r hold GT4's engine for n frames, and come back with what is to be heard
void Pull(int32_t* l, int32_t* r, uint32_t n)
{
    static Heard refL, refR, simL, simR;
    static float refPow = 0, simPow = 0, sideL = 1, sideR = 1, gainL = 0, gainR = 0, blend = 0;
    static int late = 0, held = 0;
    static const bool log = getenv("GT4_ENGINE_LOG") != nullptr;
    static uint32_t frames = 0;
    static double sumRef = 0, sumOut = 0;
    static float peakRef = 0, peakOut = 0;
    static Heard outL, outR;
    static const HANDLE dump = [] { // a test: GT4's engine and the simulated one, side by side (4 channels, 16 bits)
        const char* path = getenv("GT4_ENGINE_DUMP");
        return path ? CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
    }();

    const uint32_t read = g_read.load(), have = g_wrote.load() - read;
    const bool ok = g_ready && have >= n;
    float pl = 0, pr = 0, pw = 0, ps = 0, peak = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        const float a = float(l[i]), b = float(r[i]), ka = refL.Run(a), kb = refR.Run(b);
        pl += a * a, pr += b * b, pw += ka * ka + kb * kb;
        peakRef = std::max(peakRef, std::max(std::abs(a), std::abs(b)));
    }
    auto sample = [&](uint32_t i, int c) { return g_ring[((read + i) * 2 + c) & (kRing * 2 - 1)]; };
    if (ok)
    {
        for (uint32_t i = 0; i < n; i++)
        {
            const float ka = simL.Run(sample(i, 0)), kb = simR.Run(sample(i, 1));
            ps += ka * ka + kb * kb;
        }
        for (uint32_t i = 0; i < std::min(have, n * 2); i++) // (a chunk ahead, to be turned down before the peak and not on it)
            peak = std::max(peak, std::max(std::abs(sample(i, 0)), std::abs(sample(i, 1))));
    }
    const float dt = float(n) / 48000, inv = 1 / float(n);
    const auto ease = [dt](float seconds) { return 1 - std::exp(-dt / seconds); };
    // GT4's is followed closely; the simulated engine's own over a longer while, so that its beat and its swings stay
    refPow += ease(0.05f) * (pw * inv - refPow);
    if (ok)
        simPow = simPow <= 0 ? ps * inv : simPow + ease(ps * inv > simPow ? 0.08f : 0.35f) * (ps * inv - simPow);
    if (pl + pr > 1.0f * float(n))
        sideL += ease(0.05f) * (std::sqrt(2 * pl / (pl + pr)) - sideL), sideR += ease(0.05f) * (std::sqrt(2 * pr / (pl + pr)) - sideR);
    constexpr float kCeiling = 20000; // (-4 dB: the tyres, the wind and the other cars go on top)
    const float level = simPow > 1 ? std::min(1.12f * std::sqrt(refPow / simPow), 60.0f) : 0; // (1.12: simPow rises faster than it falls, so it reads 1 dB high)
    float wantL = level * sideL, wantR = level * sideR;
    const float most = std::max(wantL, wantR) * peak;
    if (most > kCeiling)
        wantL *= kCeiling / most, wantR *= kCeiling / most, held++;
    const float to = ok ? 1.0f : 0.0f, step = ok ? 1 / (0.15f * 48000) : 1 / (0.004f * 48000);
    if (!ok && blend > 0)
        late++;
    for (uint32_t i = 0; i < n; i++)
    {
        const float t = float(i + 1) * inv, a = float(l[i]), b = float(r[i]);
        blend = blend < to ? std::min(to, blend + step) : std::max(to, blend - step);
        const float x = i < have ? sample(i, 0) * (gainL + (wantL - gainL) * t) : 0, y = i < have ? sample(i, 1) * (gainR + (wantR - gainR) * t) : 0;
        const float u = a + (x - a) * blend, v = b + (y - b) * blend;
        if (log)
        {
            const float ku = outL.Run(u), kv = outR.Run(v);
            sumOut += ku * ku + kv * kv, peakOut = std::max(peakOut, std::max(std::abs(u), std::abs(v)));
        }
        l[i] = int32_t(u), r[i] = int32_t(v);
        if (dump != INVALID_HANDLE_VALUE)
        {
            const auto s16 = [](float s) { return int16_t(std::clamp(s, -32768.0f, 32767.0f)); };
            const int16_t four[4] = { s16(a), s16(b), s16(u), s16(v) };
            DWORD done;
            static std::vector<int16_t> hold;
            hold.insert(hold.end(), four, four + 4);
            if (hold.size() >= 32768)
                WriteFile(dump, hold.data(), DWORD(hold.size() * 2), &done, nullptr), hold.clear();
        }
    }
    gainL = wantL, gainR = wantR;
    g_read = read + std::min(have, n);
    if (log)
    {
        sumRef += pw, frames += n;
        if (frames >= 48000)
        {
            const auto db = [&](double sum) { return 10 * std::log10(sum / frames / (32768.0 * 32768.0) + 1e-12); };
            Log("engine synth: GT4's %.1f dB peak %.2f, played %.1f dB peak %.2f, turned down %d, late %d, slowest block %d us of 5000, raw peak %.2f", db(sumRef), peakRef / 32768,
                db(sumOut), peakOut / 32768, held, late, g_slow.exchange(0), g_raw.exchange(0));
            frames = 0, sumRef = sumOut = 0, peakRef = peakOut = 0, held = late = 0;
        }
    }
}
}

extern "C" int GT4_GAME_ABI gt4_engine_on()
{
    static const bool forced = getenv("GT4_ENGINE_SYNTH") != nullptr;
    return forced || GetSettings().engineSynth;
}
// a test: the car heard is the computer's (hidden races), by its place in the race
extern "C" int GT4_GAME_ABI gt4_engine_any_driver()
{
    static const bool any = getenv("GT4_ENGINE_ANY") != nullptr;
    return any;
}
// Firing Order's engine for a car, 0: none is like it
extern "C" int GT4_GAME_ABI gt4_engine_for(const char* car)
{
    const int engine = car ? EngineFor(car) : 0;
    Log("engine synth: %s: %s", car ? car : "?", engine ? "simulated" : "GT4's own sound");
    return engine;
}
// Once a frame: the hardware voices the car's engine is on, and what the engine is doing
extern "C" void GT4_GAME_ABI gt4_engine_set(unsigned voices0, unsigned voices1, const float* v)
{
    {
        std::lock_guard lock(g_m);
        g_car = { v[0], std::clamp(v[1], 0.0f, 1.0f), int(v[2]), int(v[3]), int(v[4]), int(v[5]) };
    }
    g_told = Now();
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread(Work).detach();
        hal::spu2::SetEngine(Pull);
    });
    hal::spu2::SetEngineVoices(voices0, voices1);
}
