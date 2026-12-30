// The engine simulator (src/hal/enginesim): every car the disc has, with every part GT4 sells for its engine, is drawn and heard.
//   tests/rygar/run_unit.sh builds and runs it
#include "hal/engine_wide.h"
#include "hal/enginesim/blueprint.h"
#include "hal/enginesim/listen.h"
#include "hal/enginesim/tables.h"

#include <array>
#include <atomic>
#include <complex>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <thread>

using namespace hal::sim;
static std::atomic<int> g_bad{ 0 }, g_done{ 0 };
static std::mutex g_m;
#define CHECK(x, ...) (g_done++, (x) ? void() : Fail(__LINE__, #x, __VA_ARGS__))
template <class... A> static void Fail(int line, const char* what, const char* format, A... a)
{
    std::lock_guard lock(g_m);
    if (g_bad++ < 40)
        std::printf("%s:%d: %s: ", __FILE__, line, what), std::printf(format, a...), std::puts("");
}
static const EngineFacts* Facts(const char* key)
{
    for (const EngineFacts& f : kEngineFacts)
        if (!std::strcmp(f.key, key))
            return &f;
    return nullptr;
}
static Told Tell(const CarFacts& c)
{
    Told t;
    const EngineFacts* f = Facts(c.engine);
    t.idle = 800, t.top = f && f->litres > 20 ? 2800 : std::clamp(1.35 * c.there, 5500.0, 11000.0), t.race = c.kind == 1, t.tuner = c.kind == 2;
    t.seed = SeedOf(c.label);
    return t;
}
template <class F> static void Each(size_t n, F f) // on all the processor's cores
{
    std::atomic<size_t> next{ 0 };
    std::vector<std::thread> crew;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); t++)
        crew.emplace_back([&] {
            for (size_t i; (i = next++) < n;)
                f(i);
        });
    for (std::thread& t : crew)
        t.join();
}

static void Tables()
{
    std::set<std::string> keys, cars;
    for (const EngineFacts& f : kEngineFacts)
    {
        CHECK(keys.insert(f.key).second, "%s is there twice", f.key);
        if (f.litres <= 0)
            continue;
        double cycle = 0;
        int burns = 0;
        for (const char* p = f.firing; *p; burns++)
        {
            char* end;
            cycle += std::strtod(p, &end), p = *end == ',' ? end + 1 : end;
        }
        CHECK(std::abs(cycle - 360) < 1 || std::abs(cycle - 720) < 1 || std::abs(cycle - 1080) < 1, "%s: its burns make %.0f degrees", f.key, cycle);
        CHECK(f.banks[0] == 0 || int(std::strlen(f.banks)) == burns, "%s: %d burns, banks %s", f.key, burns, f.banks);
    }
    int burn = 0;
    for (const CarFacts& c : kCarFacts)
    {
        CHECK(cars.insert(c.label).second, "%s is there twice", c.label);
        const EngineFacts* f = Facts(c.engine);
        CHECK(f, "%s has no engine %s", c.label, c.engine);
        burn += f && f->litres > 0;
    }
    CHECK(cars.size() == 722 && burn == 720, "%zu cars, %d burn something", cars.size(), burn);
}

// Every car with every part: pipes of a length there can be, and each stage of exhaust wider and with less in its silencer
static void Parts_()
{
    for (const CarFacts& c : kCarFacts)
    {
        const EngineFacts* f = Facts(c.engine);
        if (!f || f->litres <= 0)
            continue;
        const Told told = Tell(c);
        for (int turbo = 0; turbo <= 5; turbo++)
            for (int na = 0; na <= (turbo ? 0 : 3); na++)
                for (int blower = 0; blower <= (turbo ? 0 : 1); blower++)
                {
                    double pipe = 0, litres = 1e9;
                    for (int exhaust = 0; exhaust < 4; exhaust++)
                    {
                        const Blueprint b = Draw(*f, &c, told, { exhaust, turbo, na, blower, 0 });
                        const double lengths[] = { b.primary, b.front, b.middle, b.tail, b.runner, b.duct, b.snorkel };
                        for (double l : lengths)
                            CHECK(l > 0.02 && l < 6, "%s %d%d%d%d: a pipe of %.3f m", c.label, exhaust, turbo, na, blower, l);
                        CHECK(b.pipe > 0.015 && b.pipe < 0.16 && b.tailWide > 0.015, "%s: a pipe %.3f m wide", c.label, b.pipe);
                        CHECK(b.fires.size() >= 1 && b.top > b.idle, "%s", c.label);
                        CHECK(!(b.turbo && b.blower), "%s", c.label);
                        CHECK(turbo == 0 || b.turbo, "%s has no turbo with stage %d", c.label, turbo);
                        CHECK(!b.turbo || b.boost > 0.1, "%s: %.2f bar", c.label, b.boost);
                        if (told.race || told.tuner) // (theirs is open already)
                            continue;
                        CHECK(b.pipe >= pipe, "%s: narrower with exhaust %d", c.label, exhaust);
                        CHECK(b.last.kind == Box::None || b.last.litres < litres, "%s: a larger silencer with exhaust %d", c.label, exhaust);
                        pipe = b.pipe, litres = b.last.litres;
                    }
                }
    }
}

struct Heard { double loud = 0, coasts = 0, idles = 0, fizz = 0, firing = 0, jump = 0, apart = 0; bool finite = true; };
// How loud it is at one pitch
static double At(const std::vector<double>& x, size_t from, size_t n, double hz)
{
    std::complex<double> sum = 0, turn = std::polar(1.0, -2 * kPi * hz / 48000), at = 1;
    for (size_t i = 0; i < n; i++)
        sum += x[from + i] * (0.5 - 0.5 * std::cos(2 * kPi * double(i) / double(n))) * at, at *= turn;
    return std::abs(sum) / double(n) * 4;
}
// It idles, is opened up at 70% of its revs, and lifted off
static Heard Listen(const Blueprint& b)
{
    Engine e(b);
    Listener ears(b);
    ears.Balance(b);
    Heard h;
    std::vector<double> exhaust, front; // (heard from different places: their powers add, not their waves)
    const auto run = [&](double rpm, double gas, double seconds) {
        e.Hold(rpm, gas, 0.04);
        for (int i = 0; i < int(seconds * 48000); i++)
        {
            const Heard48 x = ears.Next(e);
            h.finite = h.finite && std::isfinite(x.left + x.right + x.front + x.wind);
            exhaust.push_back((x.left + x.right) / 2), front.push_back(x.front);
        }
    };
    const auto level = [&](double from, double to) { // (as the ear has it: without what is under 100 Hz)
        double s = 0;
        for (const auto* part : { &exhaust, &front })
        {
            double under = 0, under2 = 0;
            for (size_t i = size_t(std::max(0.0, from - 0.05) * 48000); i < size_t(to * 48000); i++)
            {
                double x = (*part)[i];
                under += 0.013 * (x - under), x -= under, under2 += 0.013 * (x - under2), x -= under2;
                if (i >= size_t(from * 48000))
                    s += x * x;
            }
        }
        return 10 * std::log10(s / ((to - from) * 48000) + 1e-20);
    };
    const double revs = 0.7 * b.top;
    run(b.idle, 0, 1.0), run(revs, 1, 1.0), run(revs, 0, 0.7);
    h.idles = level(0.7, 1.0), h.loud = level(1.5, 2.0), h.coasts = level(2.4, 2.7); // (its boost and the air in its plenum have gone by then)
    // how much of it is over 6 kHz (cars in recordings: -26 dB at the most, by a filter as steep as this one)
    double all = 0, over = 0;
    struct { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; } z[4];
    for (size_t i = 67200; i < 96000; i++)
    {
        double x = exhaust[i] + front[i];
        all += i >= 72000 ? x * x : 0;
        for (int k = 0; k < 4; k++)
        {
            const double w = 2 * kPi * 6000 / 48000, al = std::sin(w) * std::cos(kPi * (2 * k + 1) / 16), c = std::cos(w), a0 = 1 + al;
            const double y = ((1 + c) / 2 * (x - 2 * z[k].x1 + z[k].x2) + 2 * c * z[k].y1 - (1 - al) * z[k].y2) / a0;
            z[k] = { x, z[k].x1, y, z[k].y1 }, x = y;
        }
        over += i >= 72000 ? x * x : 0;
    }
    h.fizz = 10 * std::log10(over / all + 1e-20);
    // its firing, or half of it, is among what is loudest under 1 kHz
    const double fire = revs / 60 * double(b.fires.size()) * 360 / b.cycle, turn = revs / 60 / 2;
    double most = 0, mine = 0;
    for (double f = turn; f < std::max(1000.0, 1.2 * fire); f += turn)
    {
        const double a = std::hypot(At(exhaust, 72000, 24000, f), At(front, 72000, 24000, f));
        most = std::max(most, a);
        if (std::abs(f - fire) < turn / 2 || std::abs(f - fire / 2) < turn / 2 || std::abs(f - 1.5 * fire) < turn / 2 || std::abs(f - 2 * fire) < turn / 2)
            mine = std::max(mine, a);
    }
    h.firing = 20 * std::log10(mine / most + 1e-20);
    // 10 ms that jump out of steady running (or two burns of it, if those take longer: one cylinder is all jumps)
    const size_t some = size_t(std::max(480.0, 96000 / fire));
    for (size_t at = 72000; at + some <= 96000; at += some)
        h.jump = std::max(h.jump, level(double(at) / 48000, double(at + some) / 48000) - h.loud);
    return h;
}

static void Sounds()
{
    // Every car as sold, and one of each engine with each part there is for it
    struct One { const CarFacts* car; Parts parts; };
    std::vector<One> all;
    std::set<std::string_view> seen;
    size_t n = 0;
    for (const CarFacts& c : kCarFacts)
    {
        const EngineFacts* f = Facts(c.engine);
        if (!f || f->litres <= 0)
            continue;
        all.push_back({ &c, {} });
        if (seen.insert(c.engine).second && c.kind == 0)
        {
            static constexpr Parts kits[8] = { { 1, 0, 0, 0, 0 }, { 2, 0, 1, 0, 0 }, { 3, 0, 3, 0, 0 }, { 3, 5, 0, 0, 0 }, { 0, 1, 0, 0, 0 }, { 2, 3, 0, 0, 0 }, { 0, 0, 0, 1, 0 }, { 3, 0, 2, 1, 0 } };
            all.push_back({ &c, kits[n++ % 8] });
        }
    }
#ifdef FEW
    for (size_t i = 0; i < 24; i++)
        all[i] = all[i * all.size() / 24];
    all.resize(24);
#endif
    std::vector<Heard> h(all.size());
    Each(all.size(), [&](size_t i) { h[i] = Listen(Draw(*Facts(all[i].car->engine), all[i].car, Tell(*all[i].car), all[i].parts)); });
    int fires = 0;
    std::vector<double> falls, highs;
    for (size_t i = 0; i < all.size(); i++)
    {
        const Parts& p = all[i].parts;
        const char* l = all[i].car->label;
        CHECK(h[i].finite, "%s %d%d%d%d", l, p.exhaust, p.turbo, p.na, p.blower);
        CHECK(h[i].loud > h[i].idles + 6 && h[i].loud < h[i].idles + 60, "%s %d%d%d%d: idles at %.1f dB, %.1f under power", l, p.exhaust, p.turbo, p.na, p.blower, h[i].idles, h[i].loud);
        CHECK(h[i].coasts < h[i].loud, "%s %d%d%d%d: coasts %.1f dB louder", l, p.exhaust, p.turbo, p.na, p.blower, h[i].coasts - h[i].loud);
        CHECK(h[i].fizz < -20, "%s %d%d%d%d: %.1f dB of it over 6 kHz", l, p.exhaust, p.turbo, p.na, p.blower, h[i].fizz);
        CHECK(h[i].jump < 6.5, "%s %d%d%d%d: 10 ms of it %.1f dB over the rest", l, p.exhaust, p.turbo, p.na, p.blower, h[i].jump);
        fires += h[i].firing > -9, falls.push_back(h[i].loud - h[i].coasts), highs.push_back(h[i].fizz);
    }
    std::sort(falls.begin(), falls.end()), std::sort(highs.begin(), highs.end());
    std::printf("%zu sounds: %d with their firing among the loudest, off the throttle %.1f dB down (%.1f to %.1f), %.1f dB of it over 6 kHz\n", all.size(), fires, falls[falls.size() / 2], falls[falls.size() / 20], falls[falls.size() * 19 / 20], highs[highs.size() / 2]);
    CHECK(fires > int(all.size()) * 85 / 100, "%d", fires);
    // (an engine falls by 10 to 20 dB; the game evens that out as recordings are, engine_space.h)
    CHECK(falls[falls.size() / 2] > 5 && falls[falls.size() / 2] < 16, "%.1f dB", falls[falls.size() / 2]);
}

// A loud wave through a pipe comes out with no more energy than it went in with, whichever way it pushes
static void Pipes()
{
    for (double push : { 5000.0, -5000.0, 25000.0, -25000.0 })
    {
        Tube t;
        t.Make(1.3, kPi * 0.05 * 0.05 / 4, { 800, 1.33 }), t.leans = 2;
        double in = 0, out = 0;
        for (uint32_t i = 1; i < 4000; i++)
        {
            const double u = (i * kStep - 0.0006) / 0.0001, x = push * std::exp(-0.5 * u * u);
            t.Arrive(i), out += t.atEnd * t.atEnd, in += x * x, t.Send(i, x, 0);
        }
        CHECK(out < in && out > 0.1 * in, "%.0f Pa: %.3f of its energy comes out", push, out / in);
    }
    // and a tone gets the second harmonic that theory gives it (Fubini: 10 kPa at 200 Hz, after 3 m)
    Tube t;
    t.Make(3, 0.01, { 800, 1.33 }), t.leans = 1, t.wall = 0, t.Heat({ 801, 1.33 });
    std::complex<double> first = 0, second = 0;
    for (uint32_t i = 1; i < 19201; i++)
    {
        const double w = 2 * kPi * 200 * i * kStep;
        t.Arrive(i), t.Send(i, 10000 * std::sin(w), 0);
        if (i > 9600)
            first += t.atEnd * std::polar(1.0, -w), second += t.atEnd * std::polar(1.0, -2 * w);
    }
    const double ratio = std::abs(second) / std::abs(first);
    CHECK(ratio > 0.23 && ratio < 0.32, "the second harmonic is %.3f of the first, not 0.275", ratio);
}
// The exhaust stays about as loud next to the engine all the way up: long open pipes ring where the firing meets their note, and one that is not held
// is 20 dB over the engine there and under it at the top
static void Evenly()
{
    const char* cars[] = { "stream_z_04", "hpa_golf_r32_04", "amuse_carbonr_04", "au_supra_01", "impreza_wrx_sti5_98", "supra_rz_97" };
    std::vector<double> swings(std::size(cars));
    Each(std::size(cars), [&](size_t i) {
        for (const CarFacts& c : kCarFacts)
        {
            if (std::string_view(c.label) != cars[i])
                continue;
            const Blueprint b = Draw(*Facts(c.engine), &c, Tell(c), {});
            Engine e(b);
            Listener ears(b);
            ears.Balance(b);
            double most = -99, least = 99;
            for (double r = 0.4; r < 1.01; r += 0.1)
            {
                e.Hold(r * b.top, 1, 0.05);
                double exhaust = 0, front = 0;
                Ear a, f;
                for (int k = 0; k < 67200; k++) // (more than a second: it swells and fades some dB, each part by itself)
                {
                    const Heard48 h = ears.Next(e);
                    const double x = a.Run(h.left), y = f.Run(h.front);
                    if (k >= 7200)
                        exhaust += x * x, front += y * y;
                }
                const double over = 10 * std::log10(exhaust / front);
                most = std::max(most, over), least = std::min(least, over);
            }
            swings[i] = most - least;
        }
    });
    for (size_t i = 0; i < std::size(cars); i++)
        CHECK(swings[i] > 0 && swings[i] < 15, "%s: its exhaust over its engine goes %.1f dB up and down with the revs", cars[i], swings[i]);
}
// The throttle shuts without a thump from the intake, one plate or one a cylinder: the air stops as it does in a car, not within 10 ms
static void Shuts()
{
    for (const char* car : { "m3_04", "supra_rz_97" })
        for (const CarFacts& c : kCarFacts)
        {
            if (std::string_view(c.label) != car)
                continue;
            const Blueprint b = Draw(*Facts(c.engine), &c, Tell(c), {});
            Engine e(b);
            Listener ears(b);
            ears.Balance(b);
            Ear ear;
            const auto hear = [&](int n) {
                double s = 0;
                for (int i = 0; i < n; i++)
                {
                    const double x = ear.Run(ears.Next(e).intake);
                    s += x * x;
                }
                return 10 * std::log10(s / n + 1e-20);
            };
            e.Hold(0.75 * b.top, 1, 0);
            hear(38400);
            const double power = hear(9600);
            e.Hold(0.75 * b.top, 0, 0.06);
            double most = -99;
            for (int i = 0; i < 30; i++)
                most = std::max(most, hear(480));
            CHECK(most < power + 7, "%s: its intake thumps %.1f dB over what it is under power as the throttle shuts", car, most - power);
        }
}
static Blueprint Four(double boost)
{
    Blueprint b;
    b.fires = { { 0, 0 }, { 180, 0 }, { 360, 0 }, { 540, 0 } };
    b.last = { Box::Chambers, 14, 0.45, 0.05, 0.55 };
    if (boost > 0)
        b.turbo = true, b.boost = boost, b.squeeze = 9;
    return b;
}
// The pressure its cylinders reach, and what goes through its inlet, at a throttle
static std::pair<double, double> Breathe(const Blueprint& b, double rpm, double gas)
{
    Engine e(b);
    e.Hold(rpm, gas, 0);
    double most = 0, drawn = 0;
    for (int i = 0; i < 3 * 96000; i++)
    {
        e.Step();
        if (i < 2 * 96000)
            continue;
        drawn += std::abs(e.Draws()) / 96000;
        for (size_t c = 0; c < b.fires.size(); c++)
            most = std::max(most, e.CylinderPressure(c) / 1e5);
    }
    return { most, drawn };
}
// What goes off in the exhaust while it coasts is heard, more so the harder it is, and is gone as soon as in a car
static void Bangs()
{
    const Blueprint four = Four(0.6);
    // Strong burns excite a short direct vibration. With the gas shut it dies out.
    Engine strikes(four);
    strikes.Hold(4800, 1, 0);
    double hardest = 0;
    for (int step = 0; step < 48000; step++)
    {
        strikes.Step();
        hardest = std::max(hardest, strikes.Strike());
    }
    strikes.Hold(4800, 0, 0);
    for (int step = 0; step < 9600; step++)
        strikes.Step();
    CHECK(hardest > 0.1 && hardest <= 1.75 && strikes.Strike() < 1e-6, "hardest strike %.3f, then %.6f", hardest, strikes.Strike());
    double before = 0;
    for (double size : { 0.0, 0.3, 1.0 })
    {
        Engine e(four);
        Listener ears(four);
        e.Hold(0.65 * four.top, 0, 0);
        Ear ear;
        const auto hear = [&](int n) {
            double s = 0;
            for (int i = 0; i < n; i++)
            {
                const double x = ear.Run(ears.Next(e).left);
                s += x * x;
            }
            return 10 * std::log10(s / n + 1e-20);
        };
        hear(24000);
        const double coasts = hear(24000);
        if (size > 0)
            e.Bang(size, 0.0003);
        double most = -99;
        for (int i = 0; i < 10; i++)
            most = std::max(most, hear(480));
        hear(7200);
        CHECK(size == 0 || most > before + 2, "a bang of %.1f: %.1f dB, and %.1f with less", size, most, before);
        CHECK(hear(24000) < coasts + 3, "a bang of %.1f goes on", size);
        before = most;
    }
    // Until it goes off even the turbulence of the running engine must be the same.
    Engine running(four);
    running.Hold(4800, 1, 0);
    for (int i = 0; i < 24000; i++)
        running.Step();
    Engine waiting = running;
    waiting.Bang(1, 0.0005, 173 / 48000.0);
    int different = 0;
    for (int i = 0; i < 346; i++)
    {
        const auto a = running.Step(), b = waiting.Step();
        different += a.left != b.left || a.right != b.right || a.manifold != b.manifold || a.block != b.block || a.intake != b.intake;
    }
    CHECK(!different, "%d steps changed before the bang", different);
    // One that is to go off later does so, to the moment
    std::vector<double> now, later;
    for (int in : { 0, 173 })
    {
        Engine e(four);
        Listener ears(four);
        e.Hold(800, 0, 0), e.Still();
        for (int i = 0; i < 4800; i++)
            ears.Next(e);
        e.Bang(1, 0.0005, in / 48000.0);
        for (int i = 0; i < 2400; i++)
            (in ? later : now).push_back(ears.Next(e).left);
    }
    const auto first = [](const std::vector<double>& x) {
        double top = 0;
        for (double v : x)
            top = std::max(top, std::abs(v));
        return int(std::find_if(x.begin(), x.end(), [&](double v) { return std::abs(v) > 0.3 * top; }) - x.begin());
    };
    CHECK(std::abs(first(later) - first(now) - 173) < 40, "a bang 173 frames later comes %d later", first(later) - first(now));
}
static void Breathing()
{
    // At a prescribed speed the burns still move the crank, without running away from the car.
    Engine crank(Four(0));
    crank.Hold(4800, 1, 0);
    double farthest = 0;
    for (int step = 1; step <= 96000; step++)
    {
        crank.Step();
        const double offset = std::remainder(crank.Phase(0) - 0.3 * step, 720.0);
        farthest = std::max(farthest, std::abs(offset));
    }
    CHECK(farthest > 0.25 && farthest < 20, "crank differs by as much as %.2f degrees", farthest);
    // more throttle, more air: also as it leaves its stop
    const Blueprint four = Four(0);
    double before = 0;
    for (double gas : { 0.0, 0.029, 0.031, 0.08, 0.2, 0.5, 1.0 })
    {
        const double p = Breathe(four, 5500, gas).first;
        CHECK(p > 0.93 * before, "%.0f%% throttle: %.0f bar, and %.0f with less", gas * 100, p, before);
        before = p;
    }
    CHECK(before > 45 && before < 130, "%.0f bar in a four without a turbo", before);
    // Under power an upshift takes fires out, then gives them back.
    Engine shifting(Four(0));
    shifting.Hold(4800, 1, 0);
    const auto peak = [&](int steps) {
        double high = 0;
        for (int step = 0; step < steps; step++)
        {
            shifting.Step();
            for (size_t i = 0; i < 4; i++)
                high = std::max(high, shifting.CylinderPressure(i));
        }
        return high;
    };
    peak(48000);
    const double loaded = peak(9600);
    shifting.Shift();
    peak(960);
    const double during = peak(960);
    peak(9600);
    const double after = peak(9600);
    CHECK(during < 0.8 * loaded && after > 1.25 * during, "shift pressures %.1f, %.1f, %.1f bar", loaded / 1e5, during / 1e5, after / 1e5);
    // and a bar of boost makes much more of it
    const auto plain = Breathe(four, 5500, 1), blown = Breathe(Four(1), 5500, 1);
    CHECK(blown.first > 1.25 * plain.first && blown.first < 2.6 * plain.first, "%.0f bar with a turbo, %.0f without", blown.first, plain.first);
}
// One that is two strokes, one cylinder or both keeps its cycle, and a diesel its squeeze
static void Cycles()
{
    for (const CarFacts& c : kCarFacts)
    {
        const EngineFacts* f = Facts(c.engine);
        if (!f || f->litres <= 0)
            continue;
        double cycle = 0;
        size_t burns = 0;
        for (const char* p = f->firing; *p; burns++)
        {
            char* end;
            cycle += std::strtod(p, &end), p = *end == ',' ? end + 1 : end;
        }
        const Blueprint b = Draw(*f, &c, Tell(c), {});
        CHECK(std::abs(b.cycle - cycle) < 1 && b.fires.size() == burns, "%s: %zu burns in %.0f degrees, not %zu in %.0f", c.label, b.fires.size(), b.cycle, burns, cycle);
        CHECK(!f->diesel || b.squeeze > 14, "%s: a diesel at %.1f", c.label, b.squeeze);
        CHECK(f->air != 4 || (b.turbo && b.both), "%s: without its blower", c.label);
    }
}

// What spreads the sound over time and lets its tones swell makes none of it louder, and an engine so heard is no row of clean pulses: how far its
// peaks stand out (the fourth power's mean over the second's squared: 3 for noise) is 2.2 to 3.2 in recorded ones, and more in a V8 that burbles
static void Spreads()
{
    Noise noise;
    const Air air;
    Smear smear(air.lasts, air.keeps, air.another, 1);
    double in = 0, out = 0, early = 0, all = 0;
    for (int i = 0; i < 96000; i++)
    {
        const double x = noise.Both(), y = smear.Run(x);
        if (i > 4800)
            in += x * x, out += y * y;
    }
    CHECK(std::abs(10 * std::log10(out / in)) < 0.6, "smeared, it is %.1f dB louder", 10 * std::log10(out / in));
    Smear once(air.lasts, air.keeps, air.another, 2);
    for (int i = 0; i < 48000; i++)
    {
        const double y = once.Run(i == 0);
        all += y * y, early += i < 240 ? y * y : 0;
    }
    CHECK(early < 0.5 * all && all > 0.8 && all < 1.25, "a click comes out with %.2f of it within 5 ms, %.2f in all", early / all, all);
    // With no moving paths, a metre and a bit gives one return, 160 samples later.
    Ways<1> fixed(0, air.moves, air.hz, air.longer, air.dull);
    fixed.Under(343.0 / 300);
    Noise fresh;
    double direct = 0, back = 0, rest = 0;
    for (int i = 0; i < 1024; i++)
    {
        double x[1] = { double(i == 0) };
        fixed.Run(x, fresh);
        (i == 0 ? direct : i == 160 ? back : rest) += std::abs(x[0]);
    }
    CHECK(back > 0.2 * direct && back < 0.5 * direct && rest < 1e-8, "return %.3f, direct %.3f, rest %.3f", back, direct, rest);
    Ways<1> ways(air.ways, air.moves, air.hz, air.longer, air.dull);
    double most = 0, least = 1e9, sum = 0;
    for (int k = 0; k < 40; k++)
    {
        double part = 0;
        for (int i = 0; i < 4800; i++)
        {
            double x[1] = { std::sin(2 * kPi * 500 * (k * 4800 + i) / 48000) };
            ways.Run(x, noise), part += k ? x[0] * x[0] / 2400 : 0;
        }
        if (k)
            most = std::max(most, part), least = std::min(least, part), sum += part / 39;
    }
    CHECK(most > 1.05 * least && most < 6 * least && sum > 0.4 && sum < 1.6, "a tone swells from %.2f to %.2f, %.2f in the middle", least, most, sum);
    const char* cars[] = { "supra_rz_97", "lancer_evo8_mr_gsr_04", "civic_sir2_95", "camaro_z28_302_69", "rx7_spiritr_a_02", "zonda_c12s_gmv_02" };
    std::vector<double> peaks(std::size(cars), 0.0);
    Each(std::size(cars), [&](size_t i) {
        for (const CarFacts& c : kCarFacts)
        {
            if (std::string_view(c.label) != cars[i])
                continue;
            const Blueprint b = Draw(*Facts(c.engine), &c, Tell(c), {});
            Engine e(b);
            Listener ears(b);
            ears.Balance(b), e.Hold(0.75 * b.top, 1, 0);
            double two = 0, four = 0;
            for (int k = 0; k < 96000; k++)
            {
                const Heard48 h = ears.Next(e);
                const double x = 0.5 * (h.left + h.right) + h.front;
                if (k >= 24000)
                    two += x * x / 72000, four += x * x * x * x / 72000;
            }
            peaks[i] = four / (two * two);
        }
    });
    for (size_t i = 0; i < std::size(cars); i++)
        CHECK(peaks[i] > 1.6 && peaks[i] < 5, "%s: its peaks are at %.2f", cars[i], peaks[i]);
}
// With a turbo and a blower, each turns at its own speed (they had one count between them, and played one tone at the two speeds' sum)
static void Twins()
{
    for (const CarFacts& c : kCarFacts)
    {
        const EngineFacts* f = Facts(c.engine);
        if (!f || f->air != 4)
            continue;
        const Blueprint b = Draw(*f, &c, Tell(c), {});
        Engine e(b);
        Listener ears(b);
        const double rpm = 0.6 * b.top, blower = rpm / 60 * 2.05 * 6;
        e.Hurry(12), e.Hold(rpm, 1, 0);
        std::vector<double> x(48000);
        for (int k = 0; k < 24000; k++)
            ears.Next(e);
        for (double& v : x)
            v = ears.Next(e).wind;
        double there = 0, beside = 0;
        for (int d = -6; d <= 6; d++)
            there += At(x, 0, x.size(), blower + d), beside += At(x, 0, x.size(), blower * 1.35 + d);
        CHECK(there > 2 * beside, "%s: its blower's tone at %.0f Hz is %.4f, and %.4f beside it", c.label, blower, there, beside);
    }
}

// What recording does to it: next to nothing under 40 Hz, and peaks that are rounded, as loud as they were
static void Recorded()
{
    const Air air;
    for (const auto& [hz, least, most] : { std::array{ 25.0, -40.0, -10.0 }, std::array{ 58.0, -4.0, -2.0 }, std::array{ 200.0, -0.5, 0.5 } })
    {
        Cut cut(air.cut);
        double in = 0, out = 0;
        for (int i = 0; i < 96000; i++)
        {
            const double x = std::sin(2 * kPi * hz * i / 48000), y = cut.Run(x);
            in += i >= 48000 ? x * x : 0, out += i >= 48000 ? y * y : 0;
        }
        const double db = 10 * std::log10(out / in);
        CHECK(db >= least && db <= most, "%.0f Hz comes out %.1f dB louder", hz, db);
    }
    for (double loud : { 1e-3, 1.0, 1e3 }) // (however loud it is)
    {
        Round round;
        Noise noise;
        double in = 0, out = 0, topIn = 0, topOut = 0, mean = 0, cubes = 0;
        for (int i = 0; i < 192000; i++)
        {
            const double x = loud * noise.Bell(), y = round.Run(x, air.drive);
            if (i < 48000)
                continue;
            in += x * x, out += y * y, mean += y / 144000, cubes += y * y * y / 144000, topIn = std::max(topIn, std::abs(x)), topOut = std::max(topOut, std::abs(y));
        }
        const double louder = 10 * std::log10(out / in), rounder = 20 * std::log10(topIn / topOut) + louder;
        CHECK(std::abs(louder) < 1.5 && rounder > 1.5 && std::abs(mean) < 0.05 * loud, "rounded, it is %.1f dB louder, its peaks %.1f dB lower, %.3f to one side", louder, rounder, mean / loud);
        const double leans = cubes / std::pow(out / 144000, 1.5); // (recorded cars': 0.02)
        CHECK(std::abs(leans) < 0.08, "rounded, it leans %.2f to one side", leans);
    }
}

// Between the speakers, its bass is in the middle and its treble about it, as recorded cars' are (0.9 and 0.55 alike, GT7's), and in one speaker it is as before
static void Sides()
{
    const char* cars[] = { "supra_rz_97", "mugen_s2000_00", "camaro_z28_302_69", "impreza_wrc_03" };
    std::vector<std::array<double, 3>> are(std::size(cars));
    Each(std::size(cars), [&](size_t i) {
        for (const CarFacts& c : kCarFacts)
        {
            if (std::string_view(c.label) != cars[i])
                continue;
            const Blueprint b = Draw(*Facts(c.engine), &c, Tell(c), {});
            Engine e(b);
            Listener ears(b);
            ears.Balance(b), e.Hold(0.75 * b.top, 1, 0);
            auto wide = std::make_unique<hal::Wide>();
            double low[2]{}, high[2]{}, higher[2]{}, sums[2][3]{}, was = 0, is = 0;
            for (int block = 0; block < 400; block++)
            {
                float out[480], front[240];
                double before = 0;
                for (int k = 0; k < 240; k++)
                {
                    const Heard48 h = ears.Next(e);
                    out[k * 2] = float(h.left), out[k * 2 + 1] = float(h.right), front[k] = float(h.front);
                    before += 0.25 * (h.left + h.right) * (h.left + h.right);
                }
                wide->Run(out, 240, true, front), wide->Same(front, 240);
                for (int k = 0; block >= 100 && k < 240; k++)
                {
                    const double x[2] = { out[k * 2] + front[k], out[k * 2 + 1] + front[k] };
                    double part[2][2];
                    for (int s = 0; s < 2; s++)
                        low[s] += 0.03 * (x[s] - low[s]), high[s] += 0.41 * (x[s] - high[s]), part[0][s] = low[s], higher[s] += 0.41 * (x[s] - high[s] - higher[s]), part[1][s] = x[s] - high[s] - higher[s]; // (240 Hz, 4 kHz)
                    for (int p = 0; p < 2; p++)
                        sums[p][0] += part[p][0] * part[p][1], sums[p][1] += part[p][0] * part[p][0], sums[p][2] += part[p][1] * part[p][1];
                    is += 0.25 * (out[k * 2] + out[k * 2 + 1]) * (out[k * 2] + out[k * 2 + 1]);
                }
                was += block >= 100 ? before : 0;
            }
            for (size_t p = 0; p < 2; p++)
                are[i][p] = sums[p][0] / std::sqrt(sums[p][1] * sums[p][2] + 1e-30);
            are[i][2] = 10 * std::log10(is / was);
        }
    });
    for (size_t i = 0; i < std::size(cars); i++)
    {
        CHECK(are[i][0] > 0.8, "%s: its bass is %.2f alike", cars[i], are[i][0]);
        CHECK(are[i][1] > 0.3 && are[i][1] < 0.9, "%s: its treble is %.2f alike", cars[i], are[i][1]);
        CHECK(std::abs(are[i][2]) < 0.5, "%s: %.1f dB louder in one speaker", cars[i], are[i][2]);
    }
}

// A freer exhaust is louder against the engine, by what it is to be, and brighter than what the car was sold with (a few cars, at some revs, a little
// duller: up to 6 dB before this was looked at)
static void Opens()
{
    const char* cars[] = { "supra_rz_97", "r34_skyline_gtr_00", "civic_sir2_95", "lancer_evo8_mr_gsr_04", "m3_04", "camaro_z28_302_69", "m5_05", "zonda_c12s_gmv_02" };
    std::vector<std::array<double, 4>> bright(std::size(cars)), over(std::size(cars)), wants(std::size(cars));
    Each(std::size(cars) * 4, [&](size_t n) {
        const size_t i = n / 4, stage = n % 4;
        for (const CarFacts& c : kCarFacts)
        {
            if (std::string_view(c.label) != cars[i])
                continue;
            const Blueprint sold = Draw(*Facts(c.engine), &c, Tell(c), {}), b = Draw(*Facts(c.engine), &c, Tell(c), { int(stage) });
            Engine e(b);
            Listener ears(b);
            ears.Balance(b, stage ? &sold : nullptr);
            Ear left, right, front, all;
            Cut high(1500);
            double exhaust = 0, engine = 0, whole = 0, top = 0;
            e.Hold(0.6 * b.top, 1, 0);
            for (int k = 0; k < 96000; k++)
            {
                if (k >= 24000 && k % 240 == 0)
                    e.Hold((0.6 + 0.4 * (k - 24000) / 72000) * b.top, 1, 0.005);
                const Heard48 h = ears.Next(e);
                const double l = left.Run(h.left), r = right.Run(h.right), f = front.Run(h.front), x = all.Run(0.5 * (h.left + h.right) + h.front), t = high.Run(x);
                if (k >= 24000)
                    whole += x * x, top += t * t;
                if (k >= 60000)
                    exhaust += 0.5 * (l * l + r * r), engine += f * f;
            }
            bright[i][stage] = 10 * std::log10(top / whole), over[i][stage] = 10 * std::log10(exhaust / engine), wants[i][stage] = b.exhaustOver;
        }
    });
    std::array<double, 4> brighter{};
    for (size_t i = 0; i < std::size(cars); i++)
        for (size_t stage = 0; stage < 4; stage++)
        {
            const double off = over[i][stage] - wants[i][stage], more = bright[i][stage] - bright[i][0];
            CHECK(std::abs(off) < 4.5, "%s: at stage %d its exhaust is %.1f dB off near its top", cars[i], int(stage), off);
            CHECK(more > -2.5, "%s: at stage %d it is %.1f dB brighter than as sold", cars[i], int(stage), more);
            brighter[stage] += more / double(std::size(cars));
        }
    CHECK(brighter[1] > 0 && brighter[2] > 0.7 && brighter[3] > 1.3, "each stage is %.1f, %.1f and %.1f dB brighter than as sold", brighter[1], brighter[2], brighter[3]);
}

int main()
{
    Tables(), Parts_(), Pipes(), Evenly(), Shuts(), Bangs(), Breathing(), Cycles(), Spreads(), Twins(), Recorded(), Sides(), Opens(), Sounds();
    std::printf("engine simulator: %d checks, %d failed\n", int(g_done), int(g_bad));
    return g_bad != 0;
}
