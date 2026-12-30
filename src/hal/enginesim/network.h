#pragma once
// Sound in pipes: a network of tubes whose ends meet, worked out 96,000 times a second. In each tube a wave of pressure runs each way; what
// happens where tubes meet, widen, end, or pass through a filter, a throttle or a turbine follows from the pressure and the flow there. So a
// silencer is its chambers and its packing, a crossover joins two pipes where it does, and the notes of an exhaust are those of its lengths.
// Pressures are over that of the air outside, Pa; flows m3/s; lengths m. The slow flow of the gas itself is in the waves too.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace hal::sim
{
constexpr double kPi = 3.14159265358979323846, kRate = 96000, kStep = 1 / kRate;
constexpr double kAir = 101325, kGas = 287; // Pa, J/(kg K)

struct Noise
{
    uint32_t s = 0x9E3779B9u;
    uint32_t Next() { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return s; }
    double One() { return Next() * (1.0 / 4294967296.0); } // 0 to 1
    double Both() { return One() * 2 - 1; }
    double Bell() { return (One() + One() + One() + One() + One() + One() - 3) * 1.41421356; } // about normal, deviation 1
};
struct Low // 6 dB an octave
{
    double a = 1, z = 0;
    void Set(double hz, double rate = kRate) { a = 1 - std::exp(-2 * kPi * std::min(hz, rate * 0.45) / rate); }
    double Run(double x) { return z += a * (x - z); }
};

// A gas: how fast sound runs in it, how heavy it is
struct Gas
{
    double kelvin = 300, gamma = 1.4;
    double Speed() const { return std::sqrt(gamma * kGas * kelvin); }
    double Density() const { return kAir / (kGas * kelvin); }
};

// One straight piece. Friction and heat at the wall take from a wave as it goes, more of the high notes, and more in a narrow pipe; and a
// loud wave's crest outruns its trough, until it is a shock: the rasp of an open exhaust
class Tube
{
    std::vector<float> there, back; // (rings)
    uint32_t mask = 0;
    double frames = 2; // how long it takes
    // Where its waves lean: so many samples behind what goes in, and what went from the sample before into this one
    struct Tap { uint32_t behind; float went; };
    static constexpr float kEased = 0.4f;
    std::vector<Tap> taps;
    double keep = 1, high = 1;      // what is left of the low notes and of the high ones
    Low lossThere, lossBack, streamThere, streamBack;
    double kelvinSet = 0;

    double Read(const std::vector<float>& ring, uint32_t at, double ago) const
    {
        const uint32_t n = uint32_t(ago);
        const double f = ago - n;
        return ring[(at - n) & mask] * (1 - f) + ring[(at - n - 1) & mask] * f;
    }

public:
    double length = 0.1, area = 1e-3, Z = 1, Y = 1;
    double head = 0; // times the flow squared: the pressure that is in the gas's speed
    double atEnd = 0, atStart = 0; // what arrives there now
    double wall = 1;               // how much its wall takes: 1, a bare pipe
    double leans = 1;              // how much its loud waves lean

    void Make(double metres, double m2, const Gas& gas)
    {
        length = metres, area = m2;
        uint32_t n = 16;
        while (n < length / 330 * kRate * 1.3 + 8)
            n <<= 1;
        there.assign(n, 0), back.assign(n, 0), mask = n - 1;
        Heat(gas);
        // (enough of them that a wave of 20 kPa moves by less than a sample at each)
        const double room = 0.7 * frames - 4;
        taps.clear();
        for (int i = 0, all = std::min(int(room / 2), int(std::ceil(frames * 0.17))); i < all; i++)
            taps.push_back({ uint32_t(3 + room * i / all), 0 });
    }
    // Another temperature: the waves in it are kept
    void Heat(const Gas& gas)
    {
        if (std::abs(gas.kelvin - kelvinSet) < 0.5)
            return;
        kelvinSet = gas.kelvin;
        const double c = gas.Speed(), radius = std::sqrt(area / kPi);
        Z = gas.Density() * c / area, Y = 1 / Z, head = gas.Density() / (2 * area * area);
        frames = std::max(1.15, length / c * kRate);
        // (Kirchhoff's, and turbulence on top: the gas is moving)
        const double thick = 1.5e-5 * std::pow(gas.kelvin / 293, 1.7);
        const auto takes = [&](double hz) { return std::exp(-wall * 1.8 * 1.47 * std::sqrt(kPi * hz * thick) / (radius * c) * length); };
        keep = takes(120), high = takes(4500) / keep;
        lossThere.Set(1100), lossBack.Set(1100), streamThere.Set(18), streamBack.Set(18);
    }
    double Radius() const { return std::sqrt(area / kPi); }
    void Arrive(uint32_t at)
    {
        const double x = Read(there, at, frames), y = Read(back, at, frames);
        // (what streams steadily does not go into the wall)
        const auto through = [&](double w, Low& loss, Low& stream) { const double s = stream.Run(w); return s + keep * (high * w + (1 - high) * loss.Run(w) - s); };
        atEnd = through(x, lossThere, streamThere), atStart = through(y, lossBack, streamBack);
    }
    void Send(uint32_t at, double intoStart, double intoEnd)
    {
        there[at & mask] = float(intoStart), back[at & mask] = float(intoEnd);
        // The crest comes sooner than the trough, by (gamma + 1) / 2 gamma of the wave's part of the air's pressure, until it is a shock, which wears
        // itself out: Burgers' equation, a part of it at each tap, by Godunov's flux. What it takes from one sample it gives to the next
        // and it can't make a wave louder
        if (taps.empty() || leans <= 0)
            return;
        const float k = float(leans * 8.6e-6 * frames / double(taps.size())), most = 1 / k;
        for (Tap& t : taps)
        {
            float& now = there[(at - t.behind) & mask];
            const float a = std::clamp(-now, 0.0f, most), b = std::clamp(-there[(at - t.behind + 1) & mask], -most, 0.0f);
            // (the front is a little less sharp than that: at full sharpness, an open pipe's was a papery fizz)
            const float hard = 0.5f * k * std::max(a * a, b * b), q = std::max({ 0.0f, -now, there[(at - t.behind + 1) & mask] }), eased = 0.5f * k * q * q / (1 + 0.5f * k * q);
            const float goes = hard + kEased * (eased - hard);
            now += goes - t.went, t.went = goes;
        }
    }
};

// Where tubes meet. All ends have one pressure there, and what flows in flows out
struct Meeting
{
    // (loses: how much of the gas's speed is lost in eddies there, going in or out)
    struct End { int tube; bool far_; double loses = 0, flow = 0, Y = 0; };
    std::vector<End> ends;
    double pressure = 0;
    // A small room there (m3), and one behind something that resists (packing behind a perforated wall): Pa s/m3
    double room = 0, behind = 0, resist = 0;
    double give = 0, giveBehind = 0, held = 0, heldBehind = 0;
    void Set()
    {
        // (a volume's spring, by the trapezium rule; packing keeps the gas at one temperature)
        give = room > 0 ? 2 * room / (1.35 * kAir) / kStep : 0, giveBehind = behind > 0 ? 2 * behind / (1.05 * kAir) / kStep : 0;
    }
    template<class Tubes> void Run(const Tubes& tubes, std::vector<double>& toStart, std::vector<double>& toEnd)
    {
        double flow = held, open = give, side = 0;
        if (giveBehind > 0)
            side = 1 / (resist + 1 / giveBehind), open += side, flow += side * heldBehind / giveBehind;
        for (End& e : ends)
        {
            const auto& t = tubes[size_t(e.tube)];
            e.Y = e.loses > 0 ? 1 / (t.Z + e.loses * t.head * std::abs(e.flow)) : t.Y;
            flow += 2 * (e.far_ ? t.atEnd : t.atStart) * e.Y, open += e.Y;
        }
        pressure = flow / open;
        if (give > 0)
            held = 2 * give * pressure - held;
        if (giveBehind > 0)
            heldBehind = 2 * giveBehind * (pressure - resist * side * (pressure - heldBehind / giveBehind)) - heldBehind;
        for (End& e : ends)
        {
            const auto& t = tubes[size_t(e.tube)];
            const double in = e.far_ ? t.atEnd : t.atStart;
            e.flow = (2 * in - pressure) * e.Y;
            (e.far_ ? toEnd : toStart)[size_t(e.tube)] = in - t.Z * e.flow;
        }
    }
};

// Something in the way between two tubes: it resists in step with the flow, and with its square (a hole of some area)
struct Hurdle
{
    int before, after; // (the end of one, the start of the other)
    double steady = 0, square = 0;
    double lift = 0, packs = 1; // (a compressor's: Pa more behind it than before, and how much denser)
    double flow = 0, drop = 0;
    // a hole of this area, m2, in gas of this density. fills: how much of it the gas uses
    void Hole(double m2, double density, double fills = 0.75) { const double a = std::max(m2 * fills, 1e-8); square = density / (2 * a * a); }
    void Run(double in1, double Z1, double in2, double Z2, double& out1, double& out2)
    {
        const double push = 2 * (in1 - in2) + lift, Z = Z1 + Z2 / packs + steady, a = std::abs(push);
        const double u = square > 0 ? 2 * a / (Z + std::sqrt(Z * Z + 4 * square * a)) : a / Z;
        flow = push < 0 ? -u : u;
        out1 = in1 - Z1 * flow, out2 = in2 + Z2 * flow / packs;
        drop = steady * flow + square * flow * u;
    }
};

// An open end. The low notes turn back there, the high ones leave: by its width (Levine and Schwinger). What is heard far away is how fast
// the flow through it changes
class Mouth
{
    Low turns;
    double was = 0;

public:
    int tube = 0;
    bool far_ = true;
    double flow = 0, sent = 0; // m3/s; Pa a metre away
    double density = 1.2;
    double keeps = 0.985;
    double choke = 0.1; // m3/s at the speed of sound: a stream takes some of the wave with it, as eddies
    void Set(double radius, double speed) { turns.Set(0.88 * speed / (2 * kPi * radius)), choke = kPi * radius * radius * speed; }
    double Run(double in, double Y, double extra = 0)
    {
        const double back = -keeps * std::max(0.15, 1 - 1.2 * std::abs(flow) / choke) * turns.Run(in);
        flow = (in - back) * Y + extra;
        sent = 1.2 / (4 * kPi) * (flow - was) * kRate, was = flow;
        return back;
    }
};
}
