#pragma once
// The simulated engine (engine.h) as it is heard: its exhaust's ends, and what comes of the engine itself through the car's body, at 48 kHz; and the
// sound of what blows it. One set of numbers for every car.
#include <array>

#include "hal/enginesim/engine.h"

namespace hal::sim
{
struct Heard48 { double left = 0, right = 0, front = 0, wind = 0, intake = 0; }; // Pa a metre from the exhaust; wind: 1, as loud as the engine under power

// How much of each of its sounds gets to somebody behind the car, by how high it is: the exhaust's round the car's tail and along the ground, the
// intake's and the engine's through its body; and what recording it does to it. In dB at 56 Hz and each octave above. Found with recordings of 20 cars
// with four exhausts each, and the same for every car
struct Hearing
{
    std::array<double, 8> exhaust{ 0.8, 5.6, 2.6, -4.5, -4.9, -3.6, -4.6, -6.7 };
    std::array<double, 8> intake{ -12.9, -8.9, -5.6, -2.9, 3.1, 6.2, 5.8, 4.3 };
    std::array<double, 8> block{ 7.3, 7.2, 4.2, -4.1, -0.7, 3.3, 6.0, 8.3 };
    std::array<double, 8> manifold{ 1.0, -1.9, -7.3, -11.7, -5.4, 0.3, 0.8, 0.6 };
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

class Listener
{
    static constexpr int kTaps = 47;
    std::array<double, kTaps> window{};
    std::array<std::array<double, 5>, 64> line{};
    uint32_t at = 0;
    Bell bells[5][8]; // exhaust left, right, intake, engine, and its manifold
    double loud[5]{};
    // the turbo or the blower
    Noise noise;
    double wander = 0, turn = 0, lobes = 0, rushes = 0, tone = 0, size = 1, flow = 0, beat = 0;
    Low high1, high2, low1, low2, beats;

public:
    explicit Listener(const Blueprint& b, const Hearing& h = {})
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
                want[size_t(i)] += k < 2 ? b.dull * std::max(0, i - 4) / 3.0 : k == 3 ? b.blockUp : 0;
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
        noise.s ^= uint32_t(b.seed) * 40503u;
        if (b.turbo)
        {
            // What the factory fits draws through its box: a breath. A kit's open filter lets the rush out, and a little of the wheel
            const double kit = std::clamp((b.turbineOpen - 1) / 0.6, 0.0, 1.0);
            rushes = 0.05 + 0.17 * kit, tone = 0.010 + 0.035 * kit;
            size = 2500 / std::sqrt(1 + 0.8 * kit) / std::pow(std::max(0.5, b.litres / b.turbos), 0.25);
        }
        else if (b.blower)
            rushes = 0.03, lobes = 0.09;
        if (b.both)
            lobes = 0.05;
        low1.Set(900, 48000), low2.Set(900, 48000), high1.Set(3400, 48000), high2.Set(3400, 48000), beats.Set(60, 48000);
    }
    // A recording has the exhaust, the intake and the engine as loud to each other as they are to be heard, however much quieter one of them is: under
    // power, the intake is as many dB over the engine as such an intake is (intakeOver), and the exhaust over both (exhaustOver)
    void Balance(const Blueprint& b)
    {
        Engine e(b); // (another like it: this leaves it hot, and under boost)
        double heard[3][3]{}; // the exhaust, the intake and the engine, at each of three revs
        Ear ears[4];
        for (int k = 0; k < 3; k++)
        {
            e.Hold((0.6 + 0.17 * k) * b.top, 1, 0);
            for (int i = 0; i < 9600; i++)
            {
                const Heard48 h = Next(e);
                const double left = ears[0].Run(h.left), right = ears[1].Run(h.right), intake = ears[2].Run(h.intake), rest = ears[3].Run(h.front - h.intake);
                if (i >= 4800)
                    heard[k][0] += 0.5 * (left * left + right * right), heard[k][1] += intake * intake, heard[k][2] += rest * rest;
            }
        }
        double gets = 0;
        for (const auto& x : heard)
            gets += (b.intakeOver - 10 * std::log10((x[1] + 1e-20) / (x[2] + 1e-20))) / 3;
        gets = std::pow(10, std::clamp(gets, -60.0, 60.0) / 10), loud[2] *= std::sqrt(gets);
        double over = 0;
        for (const auto& x : heard)
            over += 10 * std::log10((x[0] + 1e-20) / (x[1] * gets + x[2] + 1e-20)) / 3;
        gets = std::pow(10, std::clamp(b.exhaustOver - over, -40.0, 40.0) / 20), loud[0] *= gets, loud[1] *= gets;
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
        double y[5]{};
        for (int i = 0; i < kTaps; i++)
        {
            const auto& x = line[(at - 1 - uint32_t(i)) & 63];
            for (int k = 0; k < 5; k++)
                y[k] += window[size_t(i)] * x[size_t(k)];
        }
        for (int k = 0; k < 5; k++)
        {
            y[k] *= loud[k];
            for (Bell& b : bells[k])
                y[k] = b.Run(y[k]);
        }
        Heard48 h{ y[0], y[1], y[2] + y[3] + y[4], 0, y[2] };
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
                beat += (noise.Both() - beat) * 0.004;
                h.wind += tone * spin * spin * (0.4 + 6 * std::abs(beat)) * std::sin(2 * kPi * turn);
            }
            if (lobes > 0)
            {
                turn += e.Rpm() / 60 * 2.05 * 6 * (1 + 0.05 * wander) / 48000, turn -= std::floor(turn);
                beat += (noise.Both() - beat) * 0.003;
                const double w = 2 * kPi * turn;
                h.wind += lobes * (0.15 + 0.85 * spin) * std::sqrt(std::min(1.0, flow)) * (0.6 + 5 * std::abs(beat)) * (std::sin(w) + 0.35 * std::sin(2 * w) + 0.14 * std::sin(3 * w));
            }
        }
        return h;
    }
};
}
