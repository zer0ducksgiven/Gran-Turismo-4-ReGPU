#pragma once
// The simulated engine (engine.h) as it is heard: its exhaust's ends, and what comes of the engine itself through the car's body, at 48 kHz; and the
// sound of what blows it. One set of numbers for every car.
#include <array>
#include <future>

#include "hal/enginesim/engine.h"

namespace hal::sim
{
struct Heard48 { double left = 0, right = 0, front = 0, wind = 0, intake = 0, block = 0; }; // Pa a metre from the exhaust; wind: 1, as loud as the engine under power; the last two: what front is made of, by itself

// How much of each of its sounds gets to somebody behind the car, by how high it is: the exhaust's round the car's tail and along the ground, the
// intake's and the engine's through its body; and what recording it does to it. In dB at 56 Hz and each octave above. Found with recordings of 20 cars
// with four exhausts each, and the same for every car
struct Hearing
{
    std::array<double, 8> exhaust{ 3.8, 3.5, 4.9, -4.8, -5.0, -6.3, -8.4, -10.8 };
    std::array<double, 8> intake{ -4.1, -4.6, -1.2, -4.7, -1.6, -1.0, -1.7, 0.1 };
    std::array<double, 8> block{ 14.7, 12.1, 10.2, -2.9, 0.4, 4.1, 6.2, 9.8 };
    std::array<double, 8> manifold{ 2.4, -5.3, -9.6, -17.7, -12.7, -8.7, -10.4, -11.6 };
};

// How far it is smeared, and what swells and fades of it (Smear, Ways): found the same way
struct Air
{
    double lasts = 15, keeps = 0.75, another = 0.389;
    double ways = 0.625, moves = 0.27, hz = 7, longer = 1.919, dull = 0.08;
    double cut = 58, drive = 0.8;
};

struct Bell // a peak or a dip an octave wide
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void Set(double hz, double db, double q = 1.1)
    {
        const double A = std::pow(10, db / 40), w = 2 * kPi * hz / 48000, al = std::sin(w) / (2 * q), a0 = 1 + al / A;
        b0 = (1 + al * A) / a0, b1 = -2 * std::cos(w) / a0, b2 = (1 - al * A) / a0, a1 = b1, a2 = (1 - al / A) / a0;
    }
    double At(double hz) const // dB
    {
        const double w = 2 * kPi * hz / 48000, c = std::cos(w), c2 = std::cos(2 * w);
        const double up = b0 * b0 + b1 * b1 + b2 * b2 + 2 * (b0 * b1 + b1 * b2) * c + 2 * b0 * b2 * c2, down = 1 + a1 * a1 + a2 * a2 + 2 * (a1 + a1 * a2) * c + 2 * a2 * c2;
        return 10 * std::log10(up / down);
    }
    double Run(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2, z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Shelf // all of what is over its hz up or down, the same at the bottom
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void Set(double hz, double db)
    {
        const double A = std::pow(10, db / 40), w = 2 * kPi * hz / 48000, c = std::cos(w), al = 2 * std::sqrt(A) * std::sin(w) / 1.4142, a0 = A + 1 - (A - 1) * c + al;
        b0 = A * (A + 1 + (A - 1) * c + al) / a0, b1 = -2 * A * (A - 1 + (A + 1) * c) / a0, b2 = A * (A + 1 + (A - 1) * c - al) / a0;
        a1 = 2 * (A - 1 - (A + 1) * c) / a0, a2 = (A + 1 - (A - 1) * c - al) / a0;
    }
    double Run(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2, z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Cut // a recording has next to nothing under its hz
{
    double b0, b1, a1, a2, z1 = 0, z2 = 0;
    explicit Cut(double hz)
    {
        const double w = 2 * kPi * hz / 48000, al = std::sin(w) / 1.4142, a0 = 1 + al, c = std::cos(w);
        b0 = (1 + c) / 2 / a0, b1 = -(1 + c) / a0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
    }
    double Run(double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2, z2 = b0 * x - a2 * y;
        return y;
    }
};

// Something loud, recorded, is not as sharp as it was: its peaks are rounded, on both sides alike, and what is in it at the same time roughens
// each other. It is as loud as before, and goes by how loud it was in the last seconds: with the throttle shut it is quieter, and sharper
struct Round
{
    double power = 0, was = 0;
    double Run(double x, double drive)
    {
        if (drive <= 0)
            return x;
        power += (x * x - power) * (power < x * x ? 1 / 2400.0 : 1 / 96000.0);
        const double is = std::sqrt(power) + 1e-9, y = is * (std::tanh(drive * x / is)) / drive;
        was += (y - was) * 0.002; // (what the one side has more of is no sound)
        return (y - was) * std::sqrt(1 + 0.9 * drive * drive);
    }
};

struct Ear // how loud something is to the ear (ITU-R BS.1770)
{
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;
    double Run(double x)
    {
        const double y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2 + 1.69065929318241 * y1 - 0.73248077421585 * y2;
        const double z = y - 2 * y1 + y2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
        x2 = x1, x1 = x, y2 = y1, y1 = y, z2 = z1, z1 = z;
        return z;
    }
};

// A recorded engine is not the row of clean pulses that leaves its pipes: they come by the car's underside, the road and the walls, and each is
// smeared over some 20 ms, over the ones about it. Two ways through such a place, which add and cancel; no tone is louder for it
class Smear
{
    static constexpr int kSteps = 6;
    static constexpr uint32_t kSize = 2048;
    float line[2][kSteps][kSize]{};
    uint32_t away[2][kSteps], at = 0;
    float keeps, second, all;

public:
    // lasts: ms; another: how loud the second way is; which: no two are alike
    Smear(double lasts, double keep, double another, unsigned which) : keeps(float(keep)), second(float(another)), all(float(1 / std::sqrt(1 + another * another)))
    {
        constexpr double shares[2][kSteps] = { { 0.031, 0.067, 0.113, 0.179, 0.257, 0.353 }, { 0.041, 0.059, 0.127, 0.167, 0.271, 0.335 } };
        for (int w = 0; w < 2; w++)
            for (int i = 0; i < kSteps; i++)
                away[w][i] = uint32_t(std::clamp(int(lasts * (w ? 1.37 : 1) * 48 * shares[w][i] * (0.96 + 0.08 * ((which * 2654435761u >> (7 + i + 9 * w)) & 255) / 255)), 3, int(kSize) - 1));
    }
    double Run(double x)
    {
        float sum = 0;
        for (int w = 0; w < 2; w++)
        {
            float y = float(x);
            for (int i = 0; i < kSteps; i++)
            {
                const float was = line[w][i][(at - away[w][i]) & (kSize - 1)], in = y - keeps * was;
                line[w][i][at & (kSize - 1)] = in, y = was + keeps * in;
            }
            sum += w ? second * y : y;
        }
        at++;
        return sum * all;
    }
};
// And what comes by the road and the air behind the car does so by ways that grow longer and shorter as it all moves: its tones swell and fade, slowly
// and each by itself. As many sounds as come from one place go by the same ways
template <int kSounds> class Ways
{
    static constexpr int kMany = 3;
    static constexpr uint32_t kSize = 1024;
    float line[kSounds][kSize]{}, low[kSounds][kMany]{};
    struct Way { double to = 0, is = 0, now = 0, step = 0; } ways[kMany];
    uint32_t at = 0;
    double loud, moves, slow, longer, dull;
    uint32_t back = 0;

public:
    Ways(double loud_, double moves_, double hz, double longer_, double dull_) : loud(loud_), moves(moves_), slow(2 * kPi * hz / 1000), longer(longer_), dull(dull_) {}
    // A return along the underside travels with the car. Unlike the road's,
    // its delay stays put as each firing harmonic sweeps through its cancellations.
    void Under(double metres) { back = uint32_t(std::clamp(std::round(metres * 48000 / 343), 1.0, double(kSize - 1))); }
    void Run(double (&x)[kSounds], Noise& noise)
    {
        static constexpr double kLong[kMany] = { 26, 71, 163 }, kHow[kMany] = { 1, -0.7, 0.6 };
        for (int k = 0; k < kSounds; k++)
            line[k][at & (kSize - 1)] = float(x[k]);
        for (int w = 0; w < kMany; w++)
        {
            Way& g = ways[w];
            if (at % 48 == 0) // (a ms)
            {
                g.to += (noise.Bell() - g.to) * slow, g.is += (g.to - g.is) * slow;
                const double goal = std::clamp(longer * kLong[w] * (1 + moves * g.is / std::sqrt(slow / 4)), 2.0, double(kSize) - 4);
                g.now = g.now > 0 ? g.now : goal, g.step = (goal - g.now) / 48;
            }
            g.now += g.step;
            const uint32_t n = uint32_t(g.now);
            const float f = float(g.now - n);
            for (int k = 0; k < kSounds; k++)
            {
                const float v = line[k][(at - n) & (kSize - 1)] * (1 - f) + line[k][(at - n - 1) & (kSize - 1)] * f;
                low[k][w] += float(dull) * (v - low[k][w]);
                x[k] += kHow[w] * loud * low[k][w];
            }
        }
        const double fixed = back ? 0.36 : 0;
        for (int k = 0; k < kSounds; k++)
            x[k] = (x[k] + fixed * line[k][(at - back) & (kSize - 1)]) / std::sqrt(1 + 1.5 * loud * loud + fixed * fixed);
        at++;
    }
};

class Listener
{
    static constexpr int kTaps = 47;
    std::array<double, kTaps> window{};
    std::array<std::array<double, 5>, 64> line{};
    uint32_t at = 0;
    Bell bells[5][8]; // exhaust left, right, intake, engine, and its manifold
    double loud[5]{};
    static constexpr size_t kRevs = 11;
    static constexpr double kLowest = 0.3, kApart = 0.07, kSwing = 3, kFalls = 4, kHigh = 1500, kOpens = 900; // (of its top revs; dB; Hz)
    std::array<double, kRevs> level{}, shut{}; // what the exhaust is brought up or down by along its revs, and more so off the throttle, dB
    std::pair<size_t, double> Place(double revs) const // (which of those it is between, and how far on)
    {
        const double way = std::clamp((revs - kLowest) / kApart, 0.0, double(kRevs) - 1.001);
        return { size_t(way), way - double(size_t(way)) };
    }
    Cut cuts[5];
    Shelf open[5]; // what a freer exhaust than it was sold with lets out at the top
    Round rounds[3];
    Bell shuts[3]; // with the throttle shut
    double drive, bright = 0; // (how much of it is high, under power)
    Smear smears[2]; // the exhaust, and the engine with its intake
    Ways<2> behind;
    Ways<1> ahead;
    bool bare = false; // (Balance: as it leaves the car. What swells would be taken for the engine's own)
    // the turbo or the blower
    Noise noise;
    double wander = 0, turn = 0, lobeTurn = 0, lobeBeat = 0, lobeDrift = 0, lobes = 0, rushes = 0, tone = 0, size = 1, flow = 0, beat = 0;
    Low high1, high2, low1, low2, beats;
    Bell edge[2];

public:
    explicit Listener(const Blueprint& b, const Hearing& h = {}, const Air& a = {})
        : cuts{ Cut(a.cut), Cut(a.cut), Cut(a.cut), Cut(a.cut), Cut(a.cut) }, drive(a.drive), smears{ Smear(a.lasts, a.keeps, a.another, 1), Smear(a.lasts, a.keeps, a.another, 2) }, behind(a.ways, a.moves, a.hz, a.longer, a.dull), ahead(a.ways, a.moves, a.hz, a.longer, a.dull)
    {
        double sum = 0;
        for (int i = 0; i < kTaps; i++)
        {
            const double x = i - (kTaps - 1) / 2, w = 0.42 + 0.5 * std::cos(2 * kPi * x / (kTaps + 1)) + 0.08 * std::cos(4 * kPi * x / (kTaps + 1));
            window[size_t(i)] = w * (x == 0 ? 0.44 : std::sin(kPi * 0.44 * x) / (kPi * x)), sum += window[size_t(i)];
        }
        for (double& w : window)
            w /= sum;
        for (int k = 0; k < 5; k++)
        {
            // Bells next to each other add up: what each has to be, for all of them to be what is wanted at each octave
            std::array<double, 8> want = k < 2 ? h.exhaust : k == 2 ? h.intake : k == 3 ? h.block : h.manifold;
            for (int i = 0; i < 8; i++)
                want[size_t(i)] += b.ear[size_t(i)] + (k < 2 ? b.dull * std::max(0, i - 4) / 3.0 : k == 3 ? b.blockUp : 0);
            std::array<double, 8> has = want;
            double middle = 0;
            for (double x : want)
                middle += x / 8;
            for (double& x : has)
                x -= middle;
            loud[k] = std::pow(10, middle / 20);
            for (int go = 0; go < 60; go++)
            {
                for (int i = 0; i < 8; i++)
                    bells[k][i].Set(56 * std::pow(2.0, i), has[size_t(i)]);
                for (int i = 0; i < 8; i++)
                {
                    double all = 0;
                    for (const Bell& b2 : bells[k])
                        all += b2.At(56 * std::pow(2.0, i));
                    has[size_t(i)] = std::clamp(has[size_t(i)] + 0.4 * (want[size_t(i)] - middle - all), -36.0, 36.0);
                }
            }
        }
        // Estimate the exposed length from the join to the end of the car.
        const double under = b.middle + b.last.length + b.tail;
        behind.Under(under), ahead.Under(under);
        noise.s ^= uint32_t(b.seed) * 40503u;
        if (b.turbo)
        {
            // What the factory fits draws through its box: a breath. A kit's open filter lets the rush out, and a little of the wheel
            const double kit = std::clamp((b.turbineOpen - 1) / 0.6, 0.0, 1.0);
            rushes = 0.100 + 0.110 * kit, tone = 0.011 + 0.019 * kit;
            size = 2500 / std::sqrt(1 + 0.8 * kit) / std::pow(std::max(0.5, b.litres / b.turbos), 0.25);
        }
        else if (b.blower)
            rushes = 0.04, lobes = 0.16;
        if (b.both)
            lobes = 0.08;
        for (auto& filter : edge)
            filter.Set(std::clamp(2900 * b.rings, 2350.0, 3400.0), 6, 1.3);
        for (Bell& s : shuts)
            s.Set(1000, 3.5, 0.6);
        low1.Set(900, 48000), low2.Set(900, 48000), high1.Set(3400, 48000), high2.Set(3400, 48000), beats.Set(60, 48000);
    }
    // A recording has the exhaust, the intake and the engine as loud to each other as they are to be heard, however much quieter one of them is: under
    // power, the intake is as many dB over the engine as such an intake is (intakeOver), and the exhaust over both (exhaustOver). And it keeps them so
    // as the revs rise: the longest pipes ring 15 dB over the rest of their range where their note meets the firing, and no recording lets that by
    // sold: the same car with the exhaust it was sold with, where it has another
    void Balance(const Blueprint& b, const Blueprint* sold = nullptr)
    {
        level.fill(0), shut.fill(0);
        // Three like it, at the same time: one from low to middle revs, one from there to the top, and one that comes down with its throttle shut. Each
        // settles first: a turbine takes most of a second to fill the pipes before it (less, hurried), and is 7 dB quieter until then
        using Powers = std::array<std::array<double, 4>, kRevs>; // the exhaust, the intake, the engine, and for how long
        const auto hear = [](const Listener& like, const Blueprint& b, double from, double to, bool power, int settles, int lasts) {
            Engine e(b);
            e.Hurry(12);
            Listener l = like;
            l.bare = true;
            Ear ears[4];
            Powers heard{};
            e.Hold(from * b.top, 1, 0);
            for (int i = 0; i < settles + lasts; i++)
            {
                const double revs = from + (to - from) * std::max(0.0, double(i - settles) / lasts);
                if (i % 240 == 0)
                    e.Hold(revs * b.top, power || i < settles - 9600 ? 1 : 0, 0.005);
                const Heard48 h = l.Next(e);
                const double left = ears[0].Run(h.left), right = ears[1].Run(h.right), intake = ears[2].Run(h.intake), rest = ears[3].Run(h.block);
                if (i < settles)
                    continue;
                const auto [k, t] = l.Place(revs);
                const double is[4] = { 0.5 * (left * left + right * right), intake * intake, rest * rest, 1 };
                for (size_t q = 0; q < 4; q++)
                    heard[k][q] += (1 - t) * is[q], heard[k + 1][q] += t * is[q];
            }
            return heard;
        };
        constexpr double kMiddle = kLowest + 5 * kApart;
        auto low = std::async(std::launch::async, hear, *this, std::cref(b), kLowest, kMiddle, true, 14400, 16800), off = std::async(std::launch::async, hear, *this, std::cref(b), 1.0, kLowest, false, 24000, 16800);
        std::future<double> before;
        if (sold)
            before = std::async(std::launch::async, [sold] {
                Listener l(*sold);
                l.Balance(*sold);
                return l.bright;
            });
        Powers heard = hear(*this, b, kMiddle, 1, true, 14400, 24000), pulls = off.get();
        const Powers under = low.get();
        for (size_t k = 0; k < kRevs; k++)
            for (size_t q = 0; q < 4; q++)
                heard[k][q] += under[k][q];
        for (Powers* p : { &heard, &pulls })
            for (auto& x : *p)
                for (size_t q = 0; q < 3; q++)
                    x[q] /= std::max(1.0, x[3]);
        constexpr size_t kFrom = 4; // (from 58% of its revs up)
        double gets = 0, over = 0;
        for (size_t k = kFrom; k < kRevs; k++)
            gets += (b.intakeOver - 10 * std::log10((heard[k][1] + 1e-20) / (heard[k][2] + 1e-20))) / double(kRevs - kFrom);
        gets = std::pow(10, std::clamp(gets, -60.0, 60.0) / 10), loud[2] *= std::sqrt(gets);
        std::array<double, kRevs> has;
        for (size_t k = 0; k < kRevs; k++)
            has[k] = 10 * std::log10((heard[k][0] + 1e-20) / (heard[k][1] * gets + heard[k][2] + 1e-20));
        for (size_t k = kFrom; k < kRevs; k++)
            over += has[k] / double(kRevs - kFrom);
        double all = 0;
        for (size_t k = 0; k < kRevs; k++)
            level[k] = kSwing * std::tanh((has[k] - over) / kSwing) - (has[k] - over), all += k < kFrom ? 0 : (has[k] + level[k]) / double(kRevs - kFrom);
        // Off the throttle, some open race engines pull harder at their pipes than they push under power. Recorded ones fall, each of them
        for (size_t k = 0; k < kRevs; k++)
            shut[k] = -std::clamp(kFalls - 10 * std::log10((heard[k][0] + 1e-20) / (pulls[k][0] + 1e-20)), 0.0, 15.0);
        gets = std::pow(10, std::clamp(b.exhaustOver - all, -40.0, 40.0) / 20), loud[0] *= gets, loud[1] *= gets;
        // That was as it leaves the car, and in passing. Near its top, once it is there, and with all that is done to it, some are 5 dB off
        Engine e(b);
        e.Hurry(12);
        Listener l = *this;
        Ear ears[3];
        Cut highs[3] = { Cut(kHigh), Cut(kHigh), Cut(kHigh) };
        double sums[2][4]{ { 1e-20, 1e-20, 1e-20, 1e-20 }, { 1e-20, 1e-20, 1e-20, 1e-20 } }; // near its top, and on its way there: the exhaust, the rest, and what is high of each
        e.Hold(0.6 * b.top, 1, 0);
        for (int i = 0; i < 40800; i++)
        {
            const double revs = 0.6 + 0.4 * std::max(0, i - 14400) / 26400;
            if (i % 240 == 0)
                e.Hold(revs * b.top, 1, 0.005);
            const Heard48 h = l.Next(e);
            const double x[3] = { ears[0].Run(h.left), ears[1].Run(h.right), ears[2].Run(h.front) }, y[3] = { highs[0].Run(x[0]), highs[1].Run(x[1]), highs[2].Run(x[2]) };
            if (i < 14400)
                continue;
            double* sum = sums[revs < 0.82];
            sum[0] += 0.5 * (x[0] * x[0] + x[1] * x[1]), sum[1] += x[2] * x[2], sum[2] += 0.5 * (y[0] * y[0] + y[1] * y[1]), sum[3] += y[2] * y[2];
        }
        gets = std::pow(10, std::clamp(b.exhaustOver - 10 * std::log10(sums[0][0] / sums[0][1]), -6.0, 6.0) / 10), loud[0] *= std::sqrt(gets), loud[1] *= std::sqrt(gets);
        double out = sums[0][0] + sums[1][0], front = sums[0][1] + sums[1][1], outHigh = sums[0][2] + sums[1][2], frontHigh = sums[0][3] + sums[1][3];
        out *= gets, outHigh *= gets, bright = (outHigh + frontHigh) / (out + front);
        if (!sold)
            return;
        // The louder exhaust covers an engine that is brighter than it is, and a wide pipe is a dull one: so, a car would lose its top with what is sold
        // to open it. It is to be this much brighter than it was, all of it together; what the packing keeps of that, the engine makes up for
        const double wants = before.get() * std::pow(10, b.opens / 10) * (out + front);
        const double up = std::clamp(10 * std::log10(std::max(1e-20, wants - frontHigh) / outHigh), 0.0, 20.0);
        const double more = std::clamp(10 * std::log10(std::max(1e-20, wants - outHigh * std::pow(10, up / 10)) / frontHigh), 0.0, 4.0);
        for (int k = 0; k < 5; k++)
            open[k].Set(kOpens, k < 2 ? up : more);
    }
    Heard48 Next(Engine& e)
    {
        double air = 0;
        for (int i = 0; i < 2; i++)
        {
            const Engine::Out o = e.Step();
            line[at++ & 63] = { o.left, o.right, o.intake, o.block, o.manifold };
            air += 0.5 * e.Draws();
        }
        const auto [step, on] = Place(e.Rpm() / e.Top());
        const double evened = std::pow(10, (level[step] + (level[step + 1] - level[step]) * on + e.Coasting() * (shut[step] + (shut[step + 1] - shut[step]) * on)) / 20);
        double y[5]{};
        for (int i = 0; i < kTaps; i++)
        {
            const auto& x = line[(at - 1 - uint32_t(i)) & 63];
            for (int k = 0; k < 5; k++)
                y[k] += window[size_t(i)] * x[size_t(k)];
        }
        for (int k = 0; k < 5; k++)
        {
            y[k] = cuts[k].Run(y[k] * (k < 2 ? loud[k] * evened : loud[k]));
            for (Bell& b : bells[k])
                y[k] = b.Run(y[k]);
            y[k] = open[k].Run(y[k]);
        }
        if (bare)
            return { y[0], y[1], y[2] + y[3] + y[4], 0, y[2], y[3] + y[4] };
        const double mid = smears[0].Run(0.5 * (y[0] + y[1])), side = 0.5 * (y[0] - y[1]);
        double tail[2] = { mid + side, mid - side }, front[1] = { smears[1].Run(y[2] + y[3] + y[4]) };
        // The direct vibration follows the pressure in the manifold and the block,
        // before the long returns. Limit the travel of the panels on hard blows.
        double bite = y[3] + y[4];
        for (auto& filter : edge)
            bite = filter.Run(bite) - bite;
        const double hit = 2.4 * e.Strike() * bite;
        front[0] += hit / (1 + std::abs(hit) * 0.25);
        behind.Run(tail, noise), ahead.Run(front, noise);
        tail[0] = rounds[0].Run(tail[0], drive), tail[1] = rounds[1].Run(tail[1], drive), front[0] = rounds[2].Run(front[0], drive);
        // Recorded cars' notes from 500 to 2,000 Hz fall less than the rest as they lift, and what is under them more
        for (int k = 0; k < 3; k++)
        {
            double& x = k < 2 ? tail[k] : front[0];
            x += e.Coasting() * (0.86 * shuts[k].Run(x) - x);
        }
        Heard48 h{ tail[0], tail[1], front[0], 0, y[2], y[3] + y[4] };
        if (rushes > 0)
        {
            flow += (std::min(1.3, std::abs(air)) - flow) * 0.01;
            const double pulse = std::clamp(std::abs(air) / std::max(0.05, flow), 0.2, 2.5); // (it breathes with the engine)
            const double spin = e.Boost();
            wander += (noise.Both() - wander) * 0.0004;
            double n = high2.Run(high1.Run(noise.Both()));
            n -= low1.Run(n), n -= low2.Run(n);
            h.wind = rushes * 5 * n * spin * (0.25 + 0.75 * std::min(1.0, flow)) * pulse;
            if (tone > 0)
            {
                turn += size * (0.25 + 0.75 * std::sqrt(spin)) * (1 + 0.6 * wander) / 48000, turn -= std::floor(turn);
                beat += (noise.Both() - beat) * 0.02;
                h.wind += tone * spin * (0.2 + 5 * beat) * std::sin(2 * kPi * turn); // (a hiss about its note, more than a note)
            }
            if (lobes > 0)
            {
                lobeDrift += (noise.Bell() - lobeDrift) * 0.002; // (its belt gives, and its gears are cut by people)
                lobeTurn += e.Rpm() / 60 * 2.05 * 6 * (1 + 0.12 * lobeDrift) / 48000, lobeTurn -= std::floor(lobeTurn); // (a belt's: it does not wander)
                lobeBeat += (noise.Both() - lobeBeat) * 0.01;
                const double w = 2 * kPi * lobeTurn;
                h.wind += lobes * (0.15 + 0.85 * spin) * std::sqrt(std::min(1.0, flow)) * (0.4 + 5 * lobeBeat) * (0.6 * std::sin(w) + 0.3 * std::sin(2 * w) + 0.14 * std::sin(3 * w));
                h.wind += lobes * (0.15 + 0.85 * spin) * 2.5 * n * (1 + std::sin(w)); // (each parcel of air it lets go tears)
            }
        }
        return h;
    }
};
}
