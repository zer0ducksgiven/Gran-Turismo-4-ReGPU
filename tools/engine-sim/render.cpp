// The engine simulator without the game: a car's sound into a file.
//   render OUTDIR JOBS     where each line of JOBS is: car's label, exhaust stage 0-3, trace, name, and if it has any, turbo, NA and supercharger stage
// A trace is the idle and top revs, then a line for each moment: seconds, rpm, throttle. Writes NAME.wav (48 kHz, two sides) and NAME.rpm.txt.
// Build: c++ -std=c++20 -O2 -I. -Isrc tools/engine-sim/render.cpp -o render
#include <atomic>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>

#include "hal/enginesim/blueprint.h"
#include "hal/enginesim/listen.h"
#include "hal/enginesim/tables.h"

using namespace hal::sim;

struct Job { std::string label, trace, name; Parts parts; };
struct Moment { double at, rpm, gas; };

static bool Play(const Job& j, const std::string& dir)
{
    const CarFacts* car = nullptr;
    const EngineFacts* facts = nullptr;
    for (const CarFacts& c : kCarFacts)
        if (j.label == c.label)
            car = &c;
    for (const EngineFacts& f : kEngineFacts)
        if (car && !std::strcmp(car->engine, f.key))
            facts = &f;
    std::ifstream in(j.trace);
    Told told;
    std::vector<Moment> trace;
    Moment m;
    in >> told.idle >> told.top;
    while (in >> m.at >> m.rpm >> m.gas)
        trace.push_back(m);
    if (!facts || trace.size() < 2)
        return false;
    told.race = car->kind == 1, told.tuner = car->kind == 2;
    told.seed = SeedOf(car->label);
    const Blueprint plan = Draw(*facts, car, told, j.parts);
    Engine engine(plan);
    Listener ears(plan);
    Parts before = j.parts;
    before.exhaust = 0;
    const Blueprint sold = Draw(*facts, car, told, before);
    ears.Balance(plan, j.parts.exhaust > 0 ? &sold : nullptr);
    engine.Hold(trace[0].rpm, trace[0].gas, 0);
    for (int i = 0; i < 24000; i++)
        ears.Next(engine);
    std::vector<float> out;
    std::ofstream revs(dir + "/" + j.name + ".rpm.txt");
    double at = trace[0].at;
    for (size_t k = 1; k < trace.size(); k++)
    {
        const int n = int(std::lround((trace[k].at - at) * 48000));
        if (n <= 0)
            continue;
        engine.Hold(trace[k].rpm, trace[k].gas, n / 48000.0), at += n / 48000.0;
        for (int i = 0; i < n; i++)
        {
            const Heard48 h = ears.Next(engine);
            out.push_back(float(h.left + h.front)), out.push_back(float(h.right + h.front));
        }
        revs << at - trace[0].at << ' ' << trace[k].rpm << ' ' << trace[k].gas << '\n';
    }
    double sum = 0;
    for (float x : out)
        sum += double(x) * x;
    const float k = float(0.1 / std::max(1e-12, std::sqrt(sum / double(out.size()))));
    for (float& x : out)
        x *= k;
    const uint32_t bytes = uint32_t(out.size() * 4), rate = 48000, each = 8 * rate, sixteen = 16, all = bytes + 36;
    const uint16_t kind = 3, sides = 2, frame = 8, bits = 32;
    std::ofstream f(dir + "/" + j.name + ".wav", std::ios::binary);
    const auto put = [&](const void* p, size_t n) { f.write(static_cast<const char*>(p), std::streamsize(n)); };
    put("RIFF", 4), put(&all, 4), put("WAVEfmt ", 8), put(&sixteen, 4), put(&kind, 2), put(&sides, 2), put(&rate, 4), put(&each, 4), put(&frame, 2), put(&bits, 2), put("data", 4), put(&bytes, 4);
    put(out.data(), bytes);
    return true;
}

int main(int argc, char** argv)
{
    if (argc < 3)
        return std::puts("render OUTDIR JOBS"), 2;
    std::vector<Job> jobs;
    std::ifstream in(argv[2]);
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream s(line);
        Job j;
        if (s >> j.label >> j.parts.exhaust >> j.trace >> j.name)
            s >> j.parts.turbo >> j.parts.na >> j.parts.blower, jobs.push_back(j);
    }
    std::atomic<size_t> next{ 0 };
    std::atomic<int> failed{ 0 };
    std::vector<std::thread> crew;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); t++)
        crew.emplace_back([&] {
            for (size_t i; (i = next++) < jobs.size();)
                if (!Play(jobs[i], argv[1]))
                    std::fprintf(stderr, "can't play %s\n", jobs[i].label.c_str()), failed++;
        });
    for (std::thread& t : crew)
        t.join();
    return failed ? 1 : 0;
}
