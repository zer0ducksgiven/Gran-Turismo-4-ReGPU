// The simulated engine (Z-tune's feature engine_sounds): the player's car heard through Firing Order (third_party/firing-order,
// MIT), an engine simulated as it runs, in place of GT4's recorded loops. Which engine a car has: engine_match.h.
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

#include <bit>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>

#include "hal/engine_synth.h"
#include "hal/vspec_features.h"
#include "hal/engine_extras.h"
#include "hal/engine_flutter.h"
#include "hal/engine_shape.h"
#include "hal/engine_space.h"
#include "hal/engine_tune.h"
#include "hal/game_abi.h"
#include "hal/memory.h"
#include "hal/spu2.h"
#include "hal/vspec_engines.h"
#include "hal/engine_match.h"
#include "hal/engine_gears.h"
#include "hal/engine_sim.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
// The engines of the cars there have been, a car's from 1 (gt4_engine_for); never changed once there
std::mutex g_choiceM;
std::deque<hal::EngineChoice> g_choices;
std::deque<std::string> g_labels; // and which cars they are
struct Tables { std::string layout; double litres = 0; bool turbo = false, blower = false; }; // what GT4's say of its engine
std::deque<Tables> g_tables;
Tables TablesOf(int n)
{
    std::lock_guard lock(g_choiceM);
    return n > 0 && size_t(n) <= g_tables.size() ? g_tables[size_t(n) - 1] : Tables{};
}
hal::EngineChoice ChoiceOf(int n)
{
    std::lock_guard lock(g_choiceM);
    return n > 0 && size_t(n) <= g_choices.size() ? g_choices[size_t(n) - 1] : hal::EngineChoice{};
}
std::string LabelOf(int n)
{
    std::lock_guard lock(g_choiceM);
    return n > 0 && size_t(n) <= g_labels.size() ? g_labels[size_t(n) - 1] : std::string();
}

// What the game says of the car, once a frame
struct Car
{
    float rpm = 0, throttle = 0, speed = 0; // (speed: m/s)
    int gear = 0, engine = 0, idle = 0, top = 0, parts = 0, box = 0; // (box: the gearbox's stage)
    double at = 0; // when, s
};
std::mutex g_m;
constexpr int kPast = 8;
Car g_past[kPast]; // the last ones, the newest first
std::atomic<int64_t> g_told{ 0 }; // when, ms
std::atomic<uint32_t> g_toldLooks{ 0 }; // and how often it had looked at the controller by then

double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The car at a time: between the two frames about it, or a little on from the last. Frames come unevenly; the revs do not.
Car At(double t)
{
    std::lock_guard lock(g_m);
    Car c = g_past[0];
    int k = 1;
    while (k < kPast - 1 && g_past[k].at > t)
        k++;
    const Car &to = g_past[k - 1], &from = g_past[k];
    const double gap = to.at - from.at;
    if (gap > 0.0005 && gap < 0.1 && from.engine == to.engine)
    {
        const float f = float(std::clamp((t - from.at) / gap, 0.0, 1.0 + 0.012 / gap));
        c.rpm = std::max(0.0f, from.rpm + (to.rpm - from.rpm) * f);
        c.speed = from.speed + (to.speed - from.speed) * f;
        c.throttle = std::clamp(from.throttle + (to.throttle - from.throttle) * std::min(f, 1.0f), 0.0f, 1.0f);
    }
    return c;
}

int64_t Now()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// The game tells of its car once a frame; when it stops, the race is over. Unless the game stands still as a whole (for a second or two, where the
// renderer meets much that is new): it doesn't look at the controller either then, GT4's engine hangs on one loop, and the simulated one runs on in
// its place.
std::atomic<int64_t> g_stood{ -1000 }; // when it last stood still, ms
bool Live()
{
    const int64_t since = Now() - g_told;
    return since < 250 || (since < 5000 && Now() - g_stood < 250);
}
void Standing() // (looked at all the time, by the thread that makes the sound)
{
    const int64_t now = Now(), told = g_told, looked = hal::PadLookedAt();
    if (now - looked < 100 || now - told > 5000 || told < looked - 120) // (in a menu it looks, and has not told for a while)
        return;
    g_stood = now, hal::spu2::KeepEngine();
}

bool Stands() { return hal::Paused(Now() - g_told, hal::PadLooks() - g_toldLooks); } // paused

// The sound ready to be played
constexpr uint32_t kRing = 8192, kBlock = 240; // frames
std::atomic<uint32_t> g_ahead{ 1440 }; // how much is kept ready: 30 ms, and 10 more each time it was not enough, up to 100
float g_ring[kRing * 2];
float g_front[kRing];                              // what of it is the engine's own and its intake's: the rest is the exhaust's
std::atomic<uint32_t> g_engines{0}; // made so far
std::atomic<bool> g_factory{false}; // its turbo is as the factory fitted it
std::atomic<float> g_motorGoal{6}; // (hal::MotorGoal)
std::atomic<float> g_mild{0};       // 1: its exhaust is (hal::MildExhaust)
std::atomic<bool> g_exact{false};   // it is the simulator's (engine_sim.h), whose parts are as loud as they are
std::atomic<int64_t> g_popped{ -1000 }; // when something last went off in the simulated exhaust, ms
std::atomic<float> g_lifted{ 1 }; // how much more the simulated exhaust is turned up right now than under power
std::atomic<bool> g_coasts{true};   // (hal::Coasting)
float g_turbo[kRing], g_valve[kRing], g_bangs_[kRing], g_gears[kRing]; // over it (engine_extras.h, engine_gears.h), 1: as loud as the engine under power
std::atomic<uint32_t> g_wrote{ 0 }, g_read{ 0 };
std::atomic<bool> g_ready{ false }; // it is this car's
std::atomic<bool> g_hushed{ false }; // the game has its own engine silent
std::atomic<uint32_t> g_entries[3]{};
std::atomic<float> g_louder{ 1 }; // than an engine as sold, by its parts
std::atomic<float> g_near[2]{}; // GT4's gain at the engine and the exhaust: the view, the distance, the settings, the fades
std::atomic<float> g_away{ 9 };   // from the eye to the engine, m
std::atomic<float> g_weight{ 0 };  // how loud a car it is for its kind, 0 to 1 (hal::Surroundings)
// Where the car is to the picture's camera (gt4_engine_place), and whether it is under a roof
std::mutex g_whereM;
hal::Where g_where;
std::atomic<int64_t> g_placed{ -1000 }; // when, ms
int g_cuts = 0;                         // cameras changed
std::atomic<float> g_roofed{ 0 };       // 0 to 1: well inside a tunnel
std::atomic<float> g_gas{ 0 };    // the throttle, of the sound being made
std::atomic<int> g_bang{ 0 };     // a bang asked for by a flash, its size in thousandths
std::atomic<int> g_bangs{ 0 }, g_pops{ 0 }, g_blows{ 0 }; // (counted for the log)
std::atomic<int> g_slow{ 0 };       // the slowest block, us
std::atomic<float> g_edge{ 0 };     // what the engine was short of over 2 kHz, dB (hal::Edge)
std::atomic<float> g_raw{ 0 };      // the highest peak out of Firing Order: from 0.6 on its own stage squashes

// The sound lab (tools/engine-lab): while its file lies beside the program, the Skylines' six is as its sliders say, and
// follows them as they move
struct Lab
{
    std::filesystem::path file;
    std::filesystem::file_time_type last{};
    int64_t looked = 0;
    bool on = false;
    hal::ShapeSheet sheet;
    Lab()
    {
        wchar_t path[1024];
        const DWORD n = GetModuleFileNameW(nullptr, path, 1024);
        file = std::filesystem::path(std::wstring(path, n)).parent_path() / "engine_lab.txt";
        sheet.follow = false;
    }
    void Look()
    {
        if (Now() - looked < 100)
            return;
        looked = Now();
        std::error_code e;
        const auto time = std::filesystem::last_write_time(file, e);
        if (e)
        {
            if (on)
                sheet = {}, sheet.follow = false;
            on = false, last = {};
            return;
        }
        if (time == last)
            return;
        std::ifstream in(file);
        if (!in)
            return;
        if (!on)
            Log("engine synth: the sound lab's sliders are in use");
        hal::ShapeSheet fresh;
        for (std::string line; std::getline(in, line);)
            fresh.Line(line);
        sheet = fresh, last = time, on = true;
    }
};

using hal::Heard;

// How loud the engine is, dB of full scale as heard, flat out in the views a race is driven in. GT4's own recordings are up to
// 10 dB apart from car to car, and loudest on the grid: all engines here have one loudness and one way of rising with the revs
// and the throttle, and the parts add to that (g_louder). It is about as loud as the middle of GT4's: the tyres, the
// wind, the rain and the other cars are mixed for those, and they have more over 2 kHz to be heard by than these (hal::Edge). On
// the car (bumper, bonnet) all of that is 8 to 12 dB louder than from behind: as loud as the engine in front of one, which seemed
// far away under it. There it is turned down (kRestNear), and the engine up.
constexpr float kLoudFar = -11.5f, kLoudNear = -9.5f, kView = 0.359f, kRestNear = 0.5f; // (kView: GT4's gain in those views)
float Fall(float revs, float gas) { return -7 * (1 - std::clamp(revs, 0.0f, 1.0f)) - 4.5f * (1 - gas); } // dB
// 1 with the eye in or on the car, 0 from behind it
float Nearness() { return std::clamp((4.2f - g_away.load()) / 1.2f, 0.0f, 1.0f); }
// 1 with the eye beside the track (a replay's cameras): cars cruise past there, and GT4's recordings fall less with the throttle
float Trackside() { return std::clamp((g_away.load() - 9) / 3, 0.0f, 1.0f); }

// The gears' loudness to the engine's, from behind the car and in it, and the most it may be of what the engine has at the time
constexpr float kGearsFar = 0.38f, kGearsNear = 1.15f, kMostFar = 0.27f, kMostNear = 0.58f; // (-11 and -5 dB at most, flat out at top speed)

int FlutterBySize(int stage) // (or the one the settings have for every car)
{
    const int chosen = GetSettings().turboFlutter;
    return chosen ? chosen + 1 : stage >= 5 ? hal::kPigeon : stage == 4 ? hal::kDeep : hal::kSoft;
}
// The valve chosen for the car in the garage
void Chosen(EngineSpec& spec, int sound, int& flutter)
{
    if (sound == hal::kTurboAuto || spec.blown != Blown::Turbo)
        return;
    spec.bov = sound == hal::kTurboBlowOff ? Valve::BlowOff : Valve::Flutter;
    if (sound != hal::kTurboBlowOff)
        flutter = sound;
}

// The race that loads has told which car it is of (gt4_engine_soon): its engine takes up to 1.3 s to make, and is made by the time the race starts
struct Soon
{
    std::string label;
    int idle = 0, top = 0, parts = 0;
    bool operator==(const Soon&) const = default;
};
std::mutex g_soonM;
Soon g_soon, g_have; // the one being made ahead, and the one that is played
std::future<std::unique_ptr<hal::SimVoice>> g_soonMade;

std::unique_ptr<hal::SimVoice> MakeSim(int engine, const hal::EngineChoice& match, int idle, int top, int parts)
{
    const Tables t = TablesOf(engine);
    return hal::SimVoice::Make(LabelOf(engine), match, t.layout, t.litres, t.turbo, t.blower, idle, top, parts);
}
// ... or made now, if it was another
std::unique_ptr<hal::SimVoice> TakeSim(const Car& car, const hal::EngineChoice& match)
{
    const Soon want{ LabelOf(car.engine), car.idle, car.top, car.parts };
    std::future<std::unique_ptr<hal::SimVoice>> ahead;
    {
        std::lock_guard lock(g_soonM);
        if (g_soonMade.valid() && g_soon == want)
            ahead = std::move(g_soonMade);
        g_have = want;
    }
    if (ahead.valid())
        if (auto made = ahead.get())
        {
            Log("engine synth: made while the race loaded");
            return made;
        }
    return MakeSim(car.engine, match, car.idle, car.top, car.parts);
}

void Work()
{
    SetThreadDescription(GetCurrentThread(), L"gt4 engine sound");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    flushDenormals();
    const std::vector<EngineSpec> specs = makeEngines();
    std::unique_ptr<Engine> engine; // (Firing Order's: the sound lab's, and a test's with GT4_ENGINE_OLD=1)
    std::unique_ptr<Studio> studio;
    std::unique_ptr<hal::SimVoice> sim;
    static const bool old = [] { const char* e = getenv("GT4_ENGINE_OLD"); return e && *e == '1'; }();
    Lab lab;
    bool shaped = false, restOn = false, coasts = true;
    float filled = 0; // the throttle, as the engine has it (hal::Filled)
    hal::EngineParts rest(0);
    float restLouder = 0;
    double silenced = 0; // (hal::Silenced: how much of a car's own silencer is on it)
    hal::Shaping shape{};
    hal::ShapeTone tone;
    hal::EngineBody body;
    hal::Edge edge;
    hal::Soften soft;
    hal::Wide wide;
    EngineSpec plain; // before the lab
    hal::Extras extras;
    hal::Gears gears;
    float inside = 0, whinePow = 0, whineGain = 1;
    Heard whineHeard;
    int flutter = hal::kSoft, turboSound = hal::kTurboAuto, choices = 0, exhaust = 0; // (the stage it sounds like: a race car's is open whatever its parts say)
    std::vector<float> blower, front;
    std::future<hal::MadeEngine> next;
    Car made;
    hal::EngineChoice match;
    int gear = 0;
    double clock = 0; // the time the next block is of
    constexpr double kBehind = 0.018; // (one frame, so that there is one on each side)
    for (;;)
    {
        Standing();
        const bool stands = Stands();
        hal::spu2::SetStill(stands || g_hushed);
        if (stands || !Live())
        {
            g_ready = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        const double due = Seconds() - kBehind;
        if (std::abs(clock - due) > 0.06)
            clock = due;
        Car car = At(clock);
        lab.Look();
        const bool any = engine || sim;
        if (!any || car.engine != made.engine)
            match = ChoiceOf(car.engine);
        const bool wanted = match.engine == 8;
        if (!any || choices != hal::g_turboSoundsChanged || wanted != shaped || car.engine != made.engine || car.idle != made.idle || car.top != made.top || car.parts != made.parts || car.box != made.box || (sim && lab.on))
        {
            g_ready = false;
            choices = hal::g_turboSoundsChanged;
            const int64_t t0 = Now();
            EngineSpec spec = hal::DescribeEngine(match, specs);
            spec.idle = car.idle, spec.redline = car.top;
            const bool blown = spec.blown == Blown::Turbo, aspirated = spec.blown == Blown::None; // (as sold)
            hal::EngineParts parts(car.parts);
            const bool racer = match.race || match.open;
            if (match.tuned)
                hal::TunersExhaust(parts);
            silenced = racer ? hal::RaceExhaust(parts, match.engine, match.open) : hal::Silenced(parts, wanted);
            exhaust = parts.exhaust;
            hal::SilenceEngine(spec, silenced);
            plain = spec, shaped = wanted;
            if (next.valid())
                next.wait(), next = {};
            float louder;
            if (shaped)
            {
                shape = lab.sheet.For(parts.exhaust), louder = shape[hal::kVolume];
                rest = parts, rest.exhaust = 0; // (the exhaust is the sheet's, the turbo and the rest as other engines')
                restLouder = 0, restOn = !lab.sheet.follow;
                hal::ShapeEngine(spec, shape);
                if (restOn)
                    restLouder = hal::TuneEngine(spec, rest), louder += restLouder;
            }
            else
                louder = hal::TuneEngine(spec, parts);
            const bool factory = !racer && !match.tuned && !parts.turbo && spec.blown == Blown::Turbo;
            if (factory)
                hal::FactoryTurbo(spec);
            g_factory = factory;
            g_motorGoal = hal::MotorGoal(parts.exhaust, racer || match.tuned);
            const bool sold = !racer && !parts.exhaust;
            g_mild = sold ? 1.0f : 0.0f;
            coasts = !(factory && sold && match.code == "2JZ-GTE"); // (the Supra's was found right by ear as it was)
            g_coasts = coasts;
            tone.Set(hal::Silenced(shape, !shaped, silenced));
            g_weight = racer ? 1.0f : std::clamp((louder - 1) / 4, 0.0f, 1.0f) * (parts.exhaust >= 3 ? 1.0f : 0.6f);
            if (racer) // (as loud as a road car: it has the edge to be heard by)
                louder = 0;
            g_louder = std::pow(10.0f, louder / 20);
            flutter = factory ? int(hal::kFactory) : FlutterBySize(car.parts / 10 % 10);
            turboSound = factory ? int(hal::kTurboAuto) : hal::TurboSoundOf(LabelOf(car.engine)); // (a kit taken off again: the choice waits for the next)
            Chosen(spec, turboSound, flutter);
            const hal::sim::CarFacts* facts = hal::CarFactsOf(LabelOf(car.engine));
            gears.Set(hal::GearboxWhine(match.gears, car.box), car.top, match.seed);
            if (facts && gears.On())
            {
                const int box = facts->gears[std::clamp(car.box, 0, 3)][0] ? std::clamp(car.box, 0, 3) : 0;
                gears.Box(facts->gears[box], facts->final_[box]);
            }
            sim.reset(), engine.reset(), studio.reset();
            if (!old && !lab.on)
                sim = TakeSim(car, match);
            if (sim)
                g_coasts = coasts = true; // (its throttle is a real one, and so is what comes of it: the same for every car)
            extras.Set(spec, flutter, sold && coasts, sim ? &sim->Plan() : nullptr); // (takes the crackles and the valve over)
            if (!sim)
            {
                hal::MadeEngine m = hal::MakeEngine(spec);
                engine = std::move(m.engine), studio = std::move(m.studio);
            }
            g_exact = sim != nullptr;
            if (sim)
                g_mild = 0.0f, g_coasts = coasts = true;
            body = {}, edge.Reset(), g_engines++;
            if (!racer && (blown || aspirated))
                body.SetFamilyTone(match.engine, blown, match.code, exhaust, float(car.top));
            if (factory)
                body.SetSixTone(match.code, exhaust), body.SetAirflow(exhaust, float(car.top));
            made = car, gear = car.gear, filled = 0, clock = Seconds() - kBehind;
            Log("engine synth: %s, %.1f l%s%s, idle %d, top %d rpm, parts %05d box %d (%+.1f dB), made in %d ms, valve %d", sim ? sim->Plan().name.c_str() : spec.name.c_str(), sim ? sim->Plan().litres : spec.litres, match.race ? ", race" : "", factory ? ", factory turbo" : "", car.idle, car.top, car.parts, car.box, louder, int(Now() - t0), extras.ValveKind());
        }
        if (shaped && !sim)
        {
            const hal::Shaping& now = lab.sheet.For(exhaust);
            const bool same = hal::SameEngine(now, shape) && restOn == !lab.sheet.follow;
            if ((now != shape || !same) && (same || !next.valid())) // (while one is being made, the next change waits for it)
            {
                if (!same)
                {
                    EngineSpec spec = plain;
                    hal::ShapeEngine(spec, now);
                    restOn = !lab.sheet.follow, restLouder = restOn ? hal::TuneEngine(spec, rest) : 0;
                    if (g_factory)
                        hal::FactoryTurbo(spec);
                    Chosen(spec, turboSound, flutter);
                    extras.Set(spec, flutter, g_mild > 0 && coasts);
                    next = std::async(std::launch::async, [spec] { flushDenormals(); return hal::MakeEngine(spec); });
                }
                tone.Set(hal::Silenced(now, false, silenced)), g_louder = match.race ? 1.0f : std::pow(10.0f, (now[hal::kVolume] + restLouder) / 20);
                shape = now;
            }
        }
        if (g_wrote.load() - g_read.load() >= g_ahead)
        {
            g_ready = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        if (car.gear != gear)
        {
            if (sim && gear > 0 && car.gear > gear && car.throttle > 0.5f)
                sim->Shift();
            gear = car.gear;
            if (engine)
                engine->click();
        }
        if (const int size = g_bang.exchange(0))
            extras.Bang(float(size) / 1000), g_bangs++;
        {
            g_gas = car.throttle, g_pops += extras.pops, g_blows += extras.blows;
            static int64_t told = Now(); // (so that a player's log says what was to be heard)
            static int pops = 0, blows = 0;
            pops += extras.pops, blows += extras.blows;
            if (Now() - told > 20000)
            {
                if (pops + blows)
                    Log("engine synth: %d bangs and crackles, %d blow-offs since the last time", pops, blows);
                told = Now(), pops = blows = 0;
            }
            extras.pops = extras.blows = 0;
        }
        // (blocks are made in pairs as the sound card asks: each has its own time, and that keeps with the real one slowly)
        clock += double(kBlock) / 48000 + (due - clock) * 0.02;
        // The simulator fills its plenum itself. Limit only the plate's travel.
        if (sim)
            filled = std::clamp(car.throttle, filled - float(kBlock) / (48000 * 0.035f), filled + float(kBlock) / (48000 * 0.045f));
        else
            filled = coasts ? hal::Filled(filled, car.throttle, float(kBlock) / 48000) : car.throttle;
        float out[kBlock * 2];
        const auto t0 = std::chrono::steady_clock::now();
        if (sim)
        {
            float wind[kBlock];
            front.resize(kBlock);
            extras.Lit(int(kBlock), [&](const hal::Extras::Pocket& p, float in) { sim->Bang(p.size / g_lifted, p.lasts, in), g_popped = Now(); });
            sim->Near(inside);
            sim->Run(car.rpm, filled, out, front.data(), wind, int(kBlock));
            blower.assign(wind, wind + kBlock);
            for (float& x : blower) // (Extras plays it 0.35 as loud)
                x /= 0.35f;
        }
        else
        {
            engine->hold(car.rpm, filled, false, true, double(kBlock) / 48000);
            blower.clear(), engine->blowerTo = &blower;
            front.clear(), studio->frontTo = &front;
            studio->render(*engine, out, int(kBlock));
        }
        float extra[kBlock], valve[kBlock], bangs[kBlock], whine[kBlock]{}; // (the turbo's, its valve's, the exhaust's, the gears')
        extras.Run(hal::Frames(blower, int(kBlock)), sim ? 1.0f : 1 / 0.2f, car.throttle, car.top > 0 ? car.rpm / float(car.top) : 0, car.gear, extra, bangs, valve, int(kBlock), sim ? sim->Boost() : -1.0f);
        if (g_factory) // the recirculating valve behind the air box, about 4 dB down on lift-off
            for (float& x : valve)
                x *= 0.63f;
        if ((match.race || match.open) && match.engine != 8) // (its bangs come down with its exhaust)
            for (float& x : bangs)
                x *= 0.75f;
        // The gears are under the driver: with the eye in or on the car they are all about it, from behind they are far under the engine
        inside += (Nearness() - inside) * 0.02f;
        if (gears.On())
        {
            gears.Run(car.rpm, car.speed, car.throttle, car.gear, kGearsFar + (kGearsNear - kGearsFar) * inside, whine, int(kBlock));
            // ... and never as loud as the exhaust: that falls with the revs and the throttle, and this with it
            float sum = 0;
            for (const float x : whine)
            {
                const float k = whineHeard.Run(x);
                sum += k * k;
            }
            whinePow += (sum / float(kBlock) - whinePow) * (sum / float(kBlock) > whinePow ? 0.3f : 0.06f);
            const float engineHas = std::pow(10.0f, Fall(car.top > 0 ? car.rpm / float(car.top) : 0, car.throttle) / 20);
            const float most = (kMostFar + (kMostNear - kMostFar) * inside) * gears.Grown() * engineHas * (1 + 0.15f * (1 - car.throttle)), is = std::sqrt(whinePow);
            const float to = is > most ? most / is : 1.0f, was = whineGain;
            whineGain += (to - whineGain) * (to < whineGain ? 0.5f : 0.02f); // (back slowly: no swell after each gear change)
            for (uint32_t i = 0; i < kBlock; i++)
                whine[i] *= (was + (whineGain - was) * float(i + 1) / float(kBlock));
        }
        if (next.valid() && next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            hal::MadeEngine m = next.get(); // the lab's new one, faded in over this block
            float in[kBlock * 2];
            std::vector<float> front2;
            m.studio->frontTo = &front2;
            m.engine->hold(car.rpm, filled, false, true, double(kBlock) / 48000), m.engine->blowerTo = &blower;
            m.studio->render(*m.engine, in, int(kBlock));
            for (uint32_t i = 0; i < kBlock * 2; i++)
                out[i] += (in[i] - out[i]) * float(i / 2) / float(kBlock);
            for (uint32_t i = 0; i < kBlock; i++)
                front[i] += (front2[i] - front[i]) * float(i) / float(kBlock);
            engine = std::move(m.engine), studio = std::move(m.studio);
        }
        const auto finite = [](auto& xs) { for (float& x : xs) if (!std::isfinite(x)) x = 0; };
        if (sim)
        {
            finite(out), finite(front);
            wide.Run(out, int(kBlock), true), wide.Same(front.data(), int(kBlock));
        }
        else
        {
            // All of it goes through the tone controls and the limit as one, and what they do to the engine's part of it is done to that
            // alone too: the exhaust's is what is left, and the two together are as they were
            for (uint32_t i = 0; i < kBlock; i++)
                out[i * 2] += front[i], out[i * 2 + 1] += front[i];
            if (shaped || silenced > 0)
                tone.Run(out, int(kBlock)), tone.Same(front.data(), int(kBlock));
            finite(out), finite(front);
            body.Run(out, int(kBlock), front.data(), car.rpm);
            edge.Run(out, int(kBlock), car.throttle, front.data());
            g_edge = edge.Added();
            soft.Run(out, int(kBlock), front.data()); // (last: no edge is to hurt)
            for (uint32_t i = 0; i < kBlock; i++)
                out[i * 2] -= front[i], out[i * 2 + 1] -= front[i];
            wide.Run(out, int(kBlock)), wide.Same(front.data(), int(kBlock));
            body.Together(out, int(kBlock), front.data()), body.Bare(front.data(), int(kBlock));
            body.Balance(out, front.data(), int(kBlock), car.rpm);
        }
        const int us = int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
        if (us > g_slow)
            g_slow = us;
        for (const float x : out)
            if (std::abs(x) > g_raw)
                g_raw = std::abs(x);
        const uint32_t at = g_wrote.load();
        for (uint32_t i = 0; i < kBlock * 2; i++)
            g_ring[(at * 2 + i) & (kRing * 2 - 1)] = out[i] * 32768;
        for (uint32_t i = 0; i < kBlock; i++)
        {
            const uint32_t k = (at + i) & (kRing - 1);
            g_front[k] = front[i] * 32768, g_turbo[k] = extra[i], g_valve[k] = valve[i], g_bangs_[k] = bangs[i], g_gears[k] = whine[i];
        }
        g_wrote = at + kBlock;
    }
}

// The mixer's: l and r hold GT4's engine for n frames, and come back with what is to be heard
void Pull(int32_t* l, int32_t* r, uint32_t n)
{
    static Heard refL, refR, simL, simR;
    static hal::Source places[hal::kParts];
    static hal::Surroundings surroundings;
    static hal::Tunnel tunnel;
    flushDenormals();
    static float heardExhaust = 1, heardMotor = 1; // what each of the two is made louder by on its way out
    static float made = 1, frontPow = 0, exhaustPow = 0, known = 0;
    static int cuts = 0;
    static float refPow = 0, revs = 0, gas = 0, near = Nearness(), beside = Trackside(), simPow = 0, sideL = 1, sideR = 1, gainL = 0, gainR = 0, blend = 0, guard = 1;
    static int late = 0, held = 0;
    static const bool log = getenv("GT4_ENGINE_LOG") != nullptr;
    static uint32_t frames = 0;
    static double sumRef = 0, sumOut = 0, highRef = 0, highOut = 0;
    static hal::Over2k over[4];
    static float peakRef = 0, peakOut = 0;
    static double sumPart[hal::kParts]{};
    static Heard partHeard[hal::kParts * 2], frontHeard, exhaustHeard, muffledHeard;
    static hal::MildExhaust muffler;
    static hal::MotorGain motorGain;
    static hal::Coasting coasting;
    static Heard outL, outR;
    static const HANDLE dump = [] { // a test: GT4's engine and the simulated one, side by side (4 channels, 16 bits)
        const char* path = getenv("GT4_ENGINE_DUMP");
        return path ? CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr) : INVALID_HANDLE_VALUE;
    }();

    const uint32_t read = g_read.load(), have = g_wrote.load() - read;
    // Once there was not enough, GT4's own is heard until as much as is to be kept is there again, not back and forth between the two
    static bool filling = false;
    const uint32_t enough = g_ahead - std::min<uint32_t>(g_ahead / 4, 480);
    const bool waited = filling;
    filling = g_ready && (filling ? have < enough : have < n);
    // Until it is made, and while the race is paused, nothing is heard: GT4's own would be another engine
    static float shown = 0, gt4 = 0;
    static bool fresh = true; // (it comes in with the race, and what it is made louder by settles meanwhile: no bark)
    // (as the pause menu opens the game may stand still as a whole, for a third of a second, and tells nothing. Its own engine is off from the first)
    static float silent = 0;
    bool any = false;
    for (uint32_t i = 0; i < n && !any; i++)
        any = std::abs(l[i]) > 4 || std::abs(r[i]) > 4;
    silent = any ? 0 : silent + float(n) / 48000;
    g_hushed = silent > 0.025f;
    const bool goes = g_ready && !g_hushed && !Stands();
    fresh = !goes || (fresh && blend < 1);
    const float shownTo = goes ? 1.0f : 0.0f, gt4To = fresh ? 0.0f : 1.0f, cutStep = 1 / (0.01f * 48000);
    const bool ok = goes && have >= n && !filling;
    float pl = 0, pr = 0, pw = 0, ps = 0, peak = 0, raised = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        const float a = float(l[i]), b = float(r[i]), ka = refL.Run(a), kb = refR.Run(b);
        pl += a * a, pr += b * b, pw += ka * ka + kb * kb;
        peakRef = std::max(peakRef, std::max(std::abs(a), std::abs(b)));
        if (log)
        {
            const float ha = over[0].Run(a), hb = over[1].Run(b);
            highRef += ha * ha + hb * hb;
        }
    }
    auto exhaust = [&](uint32_t i, int c) { return g_ring[((read + i) * 2 + c) & (kRing * 2 - 1)]; };
    auto sample = [&](uint32_t i, int c) { return exhaust(i, c) + g_front[(read + i) & (kRing - 1)]; };
    float pf = 0, px = 0, pm = 0; // (the engine, the exhaust, and that behind its silencer)
    if (ok)
    {
        for (uint32_t i = 0; i < n; i++)
        {
            const float ka = simL.Run(sample(i, 0)), kb = simR.Run(sample(i, 1));
            ps += ka * ka + kb * kb;
            const float f = frontHeard.Run(g_front[(read + i) & (kRing - 1)]), mid = 0.5f * (exhaust(i, 0) + exhaust(i, 1)), x = exhaustHeard.Run(mid), m = muffledHeard.Run(muffler.Run(mid, g_mild));
            pf += f * f, px += x * x, pm += m * m;
        }
        for (uint32_t i = 0; i < std::min(have, n * 2); i++) // (a chunk ahead, to be turned down before the peak and not on it)
        {
            peak = std::max(peak, std::max(std::abs(sample(i, 0)), std::abs(sample(i, 1))));
            const float f = g_front[(read + i) & (kRing - 1)] * heardMotor;
            raised = std::max(raised, std::max(std::abs(exhaust(i, 0) * heardExhaust + f), std::abs(exhaust(i, 1) * heardExhaust + f)));
        }
    }
    const float dt = float(n) / 48000, inv = 1 / float(n);
    const auto ease = [dt](float seconds) { return 1 - std::exp(-dt / seconds); };
    // GT4's is followed closely; the simulated engine's own over a longer while, so that its beat and its swings stay
    refPow += ease(0.05f) * (pw * inv - refPow);
    const bool popped = Now() - g_popped < 200; // (it stands out, and the car's loudness does not go by it)
    if (ok)
        simPow = simPow <= 0 ? ps * inv : simPow + ease(ps * inv > simPow ? (popped ? 0.6f : 0.08f) : gas < 0.3f && revs > 0.35f ? 0.09f : 0.35f) * (ps * inv - simPow);
    if (pl + pr > 1.0f * float(n))
        sideL += ease(0.05f) * (std::sqrt(2 * pl / (pl + pr)) - sideL), sideR += ease(0.05f) * (std::sqrt(2 * pr / (pl + pr)) - sideR);
    constexpr float kCeiling = 25000; // (the tyres, the wind and the other cars go on top)
    {
        std::lock_guard lock(g_m);
        const Car& car = g_past[0];
        revs += ease(0.04f) * ((car.top > 0 ? car.rpm / float(car.top) : 0) - revs), gas += ease(0.04f) * (car.throttle - gas);
    }
    near += ease(0.05f) * (Nearness() - near), beside += ease(0.05f) * (Trackside() - beside);
    // (GT4's gain also has the sound settings and the fades in it. And if its engine is silent for some other reason, so is this.)
    const auto amp = [](float db) { return 32768 * std::pow(10.0f, db / 20); };
    const float gain = std::min(std::max(g_near[0], g_near[1]) / kView, 1.6f), full = amp(kLoudFar + (kLoudNear - kLoudFar) * near + beside) * gain * g_louder;
    float want = full * std::pow(10.0f, Fall(revs, gas) / 20);
    const float there = std::min(1.0f, 30 * std::sqrt(refPow) / (want + 1));
    want *= there;
    const float level = simPow > 1 ? std::min(1.12f * want / std::sqrt(simPow), 60.0f) : 0; // (1.12: simPow rises faster than it falls, so it reads 1 dB high)
    // Where each part is heard from. The parts move apart, and the car is as loud as it was, a little less so from ahead of it
    static const bool still = [] { const char* e = getenv("GT4_ENGINE_PLACE"); return e && *e == '0'; }(); // (a test: all as from behind)
    static float weight = 0, rear = 0, engineSlow = 0, exhaustSlow = 0, muffledSlow = 0, engineNow = 0, exhaustNow = 0, muffledNow = 0, whistle = 1;
    static uint32_t engines = 0;
    float wantWhistle = 1;
    const bool seen = Now() - g_placed.load() < 250;
    hal::Aim aims[hal::kParts];
    {
        hal::Where w;
        int cut;
        {
            std::lock_guard lock(g_whereM);
            cut = g_cuts;
            if (!still)
                w = g_where;
        }
        known += ease(0.2f) * (float(seen) - known);
        const bool changed = cut != cuts;
        cuts = cut;
        for (int i = 0; i < hal::kParts; i++)
            aims[i] = hal::AimOf(w, hal::Part(i));
        const uint32_t engine = g_engines;
        if (std::exchange(engines, engine) != engine)
            engineSlow = exhaustSlow = muffledSlow = engineNow = exhaustNow = muffledNow = 0, motorGain.Start(g_motorGoal), coasting.Reset(); // (another car's)
        if (ok)
        {
            const float k = exhaustSlow > 0 ? ease(0.8f) : 1.0f;
            engineSlow += k * (pf * inv - engineSlow), exhaustSlow += k * (px * inv - exhaustSlow), muffledSlow += k * (pm * inv - muffledSlow);
            // An open exhaust is to be heard over the engine up to the top, and some engines gain 6 dB on it in the last 1,500 revs: those moments
            // count as they are. A silenced car's balance is an even one, and was found right with the average
            const float q = exhaustNow > 0 ? ease(0.1f) : 1.0f;
            engineNow += q * (pf * inv - engineNow), exhaustNow += q * (px * inv - exhaustNow), muffledNow += q * (pm * inv - muffledNow);
            const bool open = g_motorGoal < 0;
            if (gas > 0.9f && revs > 0.8f && !g_exact)
                motorGain.Learn(open ? engineNow : engineSlow, open ? exhaustNow : exhaustSlow, open ? muffledNow : muffledSlow, g_motorGoal, g_factory, hal::EngineBack(w), dt);
        }
        if (exhaustSlow > 1 && !g_exact)
            aims[hal::kFromEngine].loud *= std::pow(10.0f, hal::EngineLift(w, engineSlow / exhaustSlow, g_factory) / 20);
        wantWhistle = g_factory ? 1.0f : std::pow(10.0f, hal::WhistleLift(w, gas) / 20);
        for (int i = 0; i < hal::kParts; i++)
            places[i].Go(aims[i], changed);
        rear = hal::Inside(w) > 0.5f ? 0.0f : hal::Fronted(w, w.exhaust);
    }
    if (ok)
        frontPow += ease(0.3f) * (pf * inv - frontPow), exhaustPow += ease(0.3f) * (px * inv - exhaustPow);
    {
        const float e = aims[hal::kFromExhaust].loud, f = aims[hal::kFromEngine].loud;
        const float now = e * e * exhaustPow + f * f * frontPow, was = exhaustPow + frontPow;
        const float to = now > 1 ? std::clamp(std::sqrt(was / now), 0.6f, 1.7f) * (1 - 0.1f * rear) : 1.0f;
        made += ease(0.08f) * (to - made);
    }
    // Keep the motor lift out of the shared normalization so the exhaust stays put.
    const float motor = made * (g_exact ? 1.0f : std::pow(10.0f, motorGain.Db() / 20));
    heardMotor = motor * aims[hal::kFromEngine].loud, heardExhaust = made * aims[hal::kFromExhaust].loud * (1 - 0.29f * g_mild); // (hal::MildExhaust)
    weight = g_weight;
    const float roofed = seen ? g_roofed.load() : 0.0f;
    static int64_t before = 0;
    if (const int64_t now = Now(); now - std::exchange(before, now) > 250) // (another race's)
        tunnel.Clear();
    hal::spu2::SetRest(1 + (kRestNear - 1) * near * known);
    hal::spu2::SetHall(1 + 2 * roofed); // (the other cars, the tyres and the rest)
    // The bangs and the turbo keep to the engine's loudness under power, whatever the throttle
    static float extraGain = 0;
    static hal::MildExhaust mildL, mildR;
    static float mild = 0;
    const float mildFrom = mild;
    mild = g_mild; // (it changes with the engine only)
    // (the camera's place is known: GT4's own side of the car is not needed)
    const float eachL = sideL + (1 - sideL) * known, eachR = sideR + (1 - sideR) * known;
    // What is heard off the throttle and as it opens, to what is under power
    float even = 1;
    if (ok && g_coasts && px + pf > 1 && simPow > 1)
    {
        const float open = made * aims[hal::kFromExhaust].loud, over = (pm * open * open + pf * heardMotor * heardMotor) / (px + pf);
        even = coasting.Run(10 * std::log10(over + 1e-6f), std::sqrt(ps * inv / simPow), gas, dt, popped ? 5.0f : 1.4f);
    }
    // (a coasting engine is brought up, and what goes off in its exhaust with it: that much less has to go off)
    static float powered = 0;
    if (const float now = level * even; now > 0 && there > 0.9f)
    {
        if (gas > 0.7f || powered <= 0)
            powered += (powered <= 0 ? 1 : ease(0.3f)) * (now - powered);
        g_lifted = std::clamp(now / powered, 1.0f, 10.0f);
    }
    float wantL = level * eachL * even, wantR = level * eachR * even;
    const float most = std::max(wantL, wantR) * std::max(peak, raised); // (with the engine brought up: turned down as a whole, not flattened)
    guard += ease(0.4f) * (1 - guard); // (down at once, back slowly: no flutter)
    const float ceiling = popped ? 27000 : kCeiling; // (a bang may touch the limit for its few ms: turned down for it, the engine would duck)
    if (most * guard > ceiling)
        guard = ceiling / most, held++;
    wantL *= guard, wantR *= guard;
    const float wantExtra = full * there * 0.7f * guard; // (what is over it comes down with it: the gears stay under the exhaust)
    const float to = ok ? 1.0f : 0.0f, step = ok ? 1 / ((fresh ? 0.2f : 0.06f) * 48000) : 1 / (0.004f * 48000);
    if (filling && !waited && refPow > 100) // (each time, also with GT4's own still fading out: it would never be enough)
    {
        const uint32_t ahead = std::min(g_ahead + 480, 4800u);
        if (late++, ahead != g_ahead)
            g_ahead = ahead, Log("engine synth: not ready in time (%u of %u frames): keeping %u ready", have, n, ahead);
    }
    for (uint32_t i = 0; i < n; i++)
    {
        shown += std::clamp(shownTo - shown, -cutStep, cutStep), gt4 += std::clamp(gt4To - gt4, -cutStep, cutStep);
        const float t = float(i + 1) * inv, was[2] = { float(l[i]), float(r[i]) }, a = was[0] * gt4, b = was[1] * gt4;
        blend = blend < to ? std::min(to, blend + step) : std::max(to, blend - step);
        const uint32_t k = (read + i) & (kRing - 1);
        const bool in = i < have;
        const float gl = gainL + (wantL - gainL) * t, gr = gainR + (wantR - gainR) * t, ge = in ? extraGain + (wantExtra - extraGain) * t : 0;
        const float much = mildFrom + (mild - mildFrom) * t;
        const float xl = mildL.Run(in ? exhaust(i, 0) * gl : 0, much), xr = mildR.Run(in ? exhaust(i, 1) * gr : 0, much), front = in ? g_front[k] * 0.5f * (gl + gr) : 0;
        const auto crack = [](float e) { return std::abs(e) > 10000 ? std::copysign(10000 + 6000 * std::tanh((std::abs(e) - 10000) / 6000), e) : e; }; // (a bang's; the gears' whine stays below)
        const float bang = in ? g_bangs_[k] : 0, turbo = in ? g_turbo[k] : 0, valve = in ? g_valve[k] : 0, whine = in ? g_gears[k] : 0; // (past what is there, they are being written)
        float part[hal::kParts][2];
        places[hal::kFromExhaust].Run((0.5f * (xl + xr) * made + crack(ge * bang)), 0.5f * (xl - xr) * made, part[0][0], part[0][1]);
        places[hal::kFromEngine].Run(front * motor, 0, part[1][0], part[1][1]);
        places[hal::kFromTurbo].Run(crack(ge * (turbo * (whistle + (wantWhistle - whistle) * t) + valve)), 0, part[2][0], part[2][1]);
        places[hal::kFromGears].Run(crack(ge * whine), 0, part[3][0], part[3][1]);
        const float x = part[0][0] + part[1][0] + part[2][0] + part[3][0], y = part[0][1] + part[1][1] + part[2][1] + part[3][1];
        const auto fit = [](float s) { return std::abs(s) > 20000 ? std::copysign(20000 + 9000 * std::tanh((std::abs(s) - 20000) / 9000), s) : s; };
        float back[2], deep[2]; // of its surroundings, and of a tunnel
        const float all = 0.5f * (x + y) * blend;
        surroundings.Run(all * (1 - 0.6f * near), weight, back[0], back[1]), tunnel.Run(all, roofed, deep[0], deep[1]);
        const auto both = [&](float gt4, float ours) { return blend > 0 || ours != 0 ? fit(gt4 * (1 - blend) + ours) : gt4; };
        const float u = both(a, x * blend + (back[0] + deep[0]) * shown), v = both(b, y * blend + (back[1] + deep[1]) * shown);
        if (log)
        {
            const float ku = outL.Run(u), kv = outR.Run(v);
            for (int c = 0; c < hal::kParts * 2; c++)
            {
                const float h = partHeard[c].Run(part[c / 2][c & 1] * blend);
                sumPart[c / 2] += h * h;
            }
            const float hu = over[2].Run(u), hv = over[3].Run(v);
            highOut += hu * hu + hv * hv;
            sumOut += ku * ku + kv * kv, peakOut = std::max(peakOut, std::max(std::abs(u), std::abs(v)));
        }
        l[i] = int32_t(u), r[i] = int32_t(v);
        if (dump != INVALID_HANDLE_VALUE)
        {
            const auto s16 = [](float s) { return int16_t(std::clamp(s, -32768.0f, 32767.0f)); };
            static const bool apart = getenv("GT4_ENGINE_DUMP_EXTRAS") != nullptr; // (the throttle in the first's place; the bangs, turbo and gears in the second's)
            const int16_t four[4] = { s16(apart ? g_gas.load() * 30000 : was[0]), s16(apart ? ge * (turbo + valve + bang + whine) * blend : was[1]), s16(u), s16(v) };
            DWORD done;
            static std::vector<int16_t> hold;
            hold.insert(hold.end(), four, four + 4);
            if (hold.size() >= 32768)
                WriteFile(dump, hold.data(), DWORD(hold.size() * 2), &done, nullptr), hold.clear();
        }
    }
    gainL = wantL, gainR = wantR, extraGain = wantExtra, whistle = wantWhistle;
    if (!filling || blend > 0)
        g_read = read + std::min(have, n);
    if (log)
    {
        sumRef += pw, frames += n;
        if (frames >= 48000)
        {
            Car car;
            hal::Where place;
            {
                std::lock_guard lock(g_m);
                car = g_past[0];
            }
            {
                std::lock_guard lock(g_whereM);
                place = g_where;
            }
            const auto db = [&](double sum) { return 10 * std::log10(sum / frames / (32768.0 * 32768.0) + 1e-12); };
            Log("engine synth: GT4's %.1f dB peak %.2f, played %.1f dB peak %.2f, turned down %d, late %d, slowest block %d us of 5000, raw peak %.2f, gains %.3f %.3f gas %.2f rpm %.0f, bangs %d, pops %d, blow-offs %d, eye %.1f m, %.0f km/h, roofed %.2f, exhaust %.1f %.1f %.1f engine %.1f %.1f %.1f known %.2f made %.2f, over 2 kHz: GT4's %.1f played %.1f dB of the whole, %.1f added, exhaust %.1f engine %.1f turbo %.1f gears %.1f dB, motor %+.1f", db(sumRef), peakRef / 32768,
                db(sumOut), peakOut / 32768, held, late, g_slow.exchange(0), g_raw.exchange(0), g_near[0].load(), g_near[1].load(), g_gas.load(), car.rpm, g_bangs.exchange(0), g_pops.exchange(0), g_blows.exchange(0), g_away.load(), car.speed * 3.6f, roofed, place.exhaust.x, place.exhaust.y, place.exhaust.z, place.engine.x, place.engine.y, place.engine.z, known, made,
                10 * std::log10(highRef / (sumRef + 1) + 1e-9), 10 * std::log10(highOut / (sumOut + 1) + 1e-9), g_edge.load(), db(sumPart[0]), db(sumPart[1]), db(sumPart[2]), db(sumPart[3]), motorGain.Db());
            std::fill(std::begin(sumPart), std::end(sumPart), 0.0);
            frames = 0, sumRef = sumOut = highRef = highOut = 0, peakRef = peakOut = 0, held = late = 0;
        }
    }
}
}

int hal::TurboValve(int engine, int number)
{
    static const std::vector<EngineSpec> specs = makeEngines();
    const EngineChoice match = ChoiceOf(engine);
    if (!match.engine)
        return -1;
    EngineSpec spec = DescribeEngine(match, specs);
    EngineParts parts(number);
    const bool racer = match.race || match.open, shaped = match.engine == 8;
    if (match.tuned)
        TunersExhaust(parts);
    racer ? RaceExhaust(parts, match.engine, match.open) : Silenced(parts, shaped);
    if (shaped)
        ShapeEngine(spec, ShapeSheet().For(parts.exhaust)), parts.exhaust = 0;
    TuneEngine(spec, parts);
    if (spec.blown != Blown::Turbo || (!racer && !match.tuned && !parts.turbo))
        return -1;
    return spec.bov == Valve::None ? 0 : spec.bov == Valve::BlowOff ? 1 : FlutterBySize(number / 10 % 10);
}

// Is it heard in place of GT4's now?
extern "C" int GT4_GAME_ABI gt4_engine_heard() { return Live(); } // (also while it is being made: GT4's bangs and turbo are no part of it)
extern "C" void GT4_GAME_ABI gt4_engine_bang(int size) { g_bang = std::max(g_bang.load(), std::clamp(size, 0, 1500)); }

extern "C" unsigned GT4_GAME_ABI gt4_engine_ms() { return unsigned(Now()); }
extern "C" int GT4_GAME_ABI gt4_engine_on()
{
    static const bool on = [] { // (tests: GT4_ENGINE_SYNTH=0 or 1 goes before the feature)
        const char* e = getenv("GT4_ENGINE_SYNTH");
        return e && *e ? *e != '0' : hal::VspecFeature("engine_sounds");
    }();
    return on;
}
// a test: the car heard is the computer's (hidden races), by its place in the race
extern "C" int GT4_GAME_ABI gt4_engine_any_driver()
{
    static const bool any = getenv("GT4_ENGINE_ANY") != nullptr;
    return any;
}
// The engine for a car (its place in g_choices), 0: none is like it. The words are its row's in GT4's tables, any may be null
extern "C" int GT4_GAME_ABI gt4_engine_for(const char* car, const char* layout, const char* size, const char* valves, const char* breath, int raceAndTop)
{
    const auto text = [](const char* s) { return std::string(s ? s : ""); };
    const bool race = raceAndTop < 0;
    const hal::EngineChoice c = hal::ChooseEngine(text(car), text(layout), text(size), text(valves), text(breath), race, std::abs(raceAndTop));
    Log("engine synth: %s (%s %s %s %s%s): %s", text(car).c_str(), text(size).c_str(), text(layout).c_str(), text(valves).c_str(), text(breath).c_str(), race ? ", race" : "",
        c.engine ? "simulated" : "GT4's own sound");
    if (!c.engine)
        return 0;
    std::lock_guard lock(g_choiceM);
    const std::string air = text(breath);
    g_choices.push_back(c), g_labels.push_back(text(car));
    g_tables.push_back({ text(layout), std::atof(text(size).c_str()) / 1000 * (text(layout).rfind("Rot", 0) == 0 ? 2 : 1), air.rfind("TU", 0) == 0, air.rfind("Super", 0) == 0 });
    return int(g_choices.size());
}
int TestParts() // (a test: tuned like this, hal::EngineParts' number)
{
    static const int parts = [] { const char* e = getenv("GT4_ENGINE_PARTS"); return e && *e ? atoi(e) : -1; }();
    return parts;
}
// A race is being set up, and the car to be heard in it has this engine (a place in g_choices)
extern "C" void GT4_GAME_ABI gt4_engine_soon(int engine, int idle, int top, int parts)
{
    const Soon soon{ LabelOf(engine), idle, top, TestParts() >= 0 ? TestParts() : parts };
    const hal::EngineChoice match = ChoiceOf(engine);
    static const bool old = [] { const char* e = getenv("GT4_ENGINE_OLD"); return e && *e == '1'; }();
    if (!engine || old)
        return;
    std::lock_guard lock(g_soonM);
    if (soon == g_have || (g_soonMade.valid() && (soon == g_soon || g_soonMade.wait_for(std::chrono::seconds(0)) != std::future_status::ready))) // (nobody is to wait here)
        return;
    g_soon = soon;
    g_soonMade = std::async(std::launch::async, [=] { flushDenormals(); return MakeSim(engine, match, soon.idle, soon.top, soon.parts); });
}
// Once a frame: the three entries of GT4's sound pool the car's engine plays on (game addresses), and what the engine is doing
extern "C" void GT4_GAME_ABI gt4_engine_set(const unsigned* entries, const float* v)
{
    const int parts = TestParts();
    static const int box = [] { const char* e = getenv("GT4_ENGINE_BOX"); return e && *e ? atoi(e) : -1; }(); // (a test: with this gearbox)
    for (int i = 0; i < 3; i++)
        g_entries[i] = entries[i];
    {
        std::lock_guard lock(g_m);
        for (int i = kPast - 1; i > 0; i--)
            g_past[i] = g_past[i - 1];
        g_past[0] = { v[0], std::clamp(v[1], 0.0f, 1.0f), std::isfinite(v[9]) ? v[9] : 0.0f, int(v[2]), int(v[3]), int(v[4]), int(v[5]), parts >= 0 ? parts : int(v[6]), box >= 0 ? box : int(v[11]), Seconds() };
    }
    g_near[0] = v[7], g_near[1] = v[8], g_away = std::isfinite(v[10]) ? v[10] : 9.0f;
    g_told = Now(), g_toldLooks = hal::PadLooks();
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread(Work).detach();
        hal::spu2::SetEngine(Pull);
    });
    hal::spu2::KeepEngine();
}

// Once a picture (the race's own view, engine_synth.c): the engine, the ends of the exhaust pipes, the gears and the middle of the car
// as the camera has them, the way its nose points, and then where it is in the world and the way it points there
extern "C" void GT4_GAME_ABI gt4_engine_place(const float* v)
{
    for (int i = 0; i < 21; i++)
        if (!std::isfinite(v[i]))
            return;
    const auto spot = [v](int at) { return hal::Spot{ v[at], v[at + 1], v[at + 2] }; };
    hal::Where w{ spot(3), spot(0), spot(6), spot(9), spot(12) };
    int engine;
    {
        std::lock_guard lock(g_m);
        engine = g_past[0].engine;
    }
    static int of = -1;
    static float back = 0;
    if (std::exchange(of, engine) != engine)
        back = hal::EngineBackOf(LabelOf(engine));
    if (back > 0)
        hal::MoveEngine(w, back);
    static hal::Spot last;
    static int64_t when = 0;
    const int64_t now = Now();
    int changed = 0;
    const float dx = w.car.x - last.x, dy = w.car.y - last.y, dz = w.car.z - last.z, far_ = 2.5f + 0.15f * float(std::min<int64_t>(now - when, 100));
    if (dx * dx + dy * dy + dz * dz > far_ * far_)
        changed = 1;
    last = w.car, when = now;
    {
        std::lock_guard lock(g_whereM);
        g_where = w, g_cuts += changed;
    }
    g_roofed = hal::Roofed(v[15], v[16], v[17], v[18], v[20]);
    g_placed = now;
}

// An entry has two voices, for the change from one loop to the next as the revs move. A voice is SDDRV's record of a hardware
// one (+0x18: its number, 0 to 47; +0x10: the entry it plays for). GT4 picks them just before it writes the registers, so this
// is the time to look: a frame early, a new loop's start would be heard. An old loop is let go and dies away: still the
// engine's, until its voice starts another note.
static uint32_t Word(uint32_t address)
{
    uint32_t v;
    memcpy(&v, hal::Ptr(address), 4);
    return v;
}
void hal::EngineVoicesStep(const uint32_t notes[2])
{
    static uint32_t mine[2];
    static int ends = 0, starts = 0, writes = 0;
    if (!Live())
    {
        if (mine[0] | mine[1])
            mine[0] = mine[1] = 0, spu2::SetEngineVoices(0, 0);
        return;
    }
    uint32_t now[2]{};
    for (const auto& e : g_entries)
        if (const uint32_t entry = e)
            for (uint32_t i = 0; i < 2; i++)
                if (const uint32_t voice = Word(entry + i * 0x18))
                {
                    const int n = int16_t(Word(voice + 0x18));
                    if (n >= 0 && n < 48 && Word(voice + 0x10) == entry)
                        now[n / 24] |= 1u << (n % 24);
                }
    for (int c = 0; c < 2; c++)
    {
        const uint32_t tail = mine[c] & ~now[c] & ~notes[c];
        starts += std::popcount(now[c] & ~mine[c]), ends += std::popcount(mine[c] & ~now[c]);
        mine[c] = now[c] | tail;
    }
    spu2::SetEngineVoices(mine[0], mine[1]);
    if (getenv("GT4_ENGINE_LOG") && ++writes % 600 == 0)
        Log("engine synth: loops begun %d, let go %d in 600 writes", starts, ends), starts = ends = 0;
}
