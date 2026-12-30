// The turbo's sound chosen per car: a wrench on the settings page's Turbine Kit row (vspec_script.cpp's TurboWrench) opens a page
// with the choice and a preview. Kept in turbo_sounds.ini beside the memory cards, "car = pigeon", outside the save.
#define NOMINMAX
#include <windows.h>
#undef near
#undef far

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

#include "hal/cheats.h"
#include "hal/engine_air.h"
#include "hal/engine_flutter.h"
#include "hal/engine_synth.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/spu2.h"
#include "host/log.h"

extern "C" int GT4_GAME_ABI gt4_engine_of_car(const char* label); // src/game/runtime/engine_synth.c

std::atomic<int> hal::g_turboSoundsChanged{ 0 };

namespace
{
constexpr struct { const char *key, *words; } kSounds[hal::kTurboSounds] = {
    { "auto", "Automatic" }, { "blowoff", "Blow-off" }, { "soft", "Soft Flutter" }, { "deep", "Deep Flutter" }, { "pigeon", "Pigeon Flutter" },
    { "rapid", "Rapid Flutter" }, { "chirp", "Chirping Flutter" }, { "falling", "Falling Flutter" } };
static_assert(int(hal::kTurboFalling) == int(hal::kFalling) && int(hal::kTurboSounds) == int(hal::kFactory));

std::mutex g_m; // the choices
bool g_read = false;
std::filesystem::path g_file;
std::map<std::string, int> g_chosen;

// (the card may be another one by now)
void Read()
{
    const std::filesystem::path file = hal::CardRoot() / "turbo_sounds.ini";
    if (g_read && file == g_file)
        return;
    g_read = true, g_file = file, g_chosen.clear();
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
    {
        const auto word = [&](size_t from, size_t to) { // without the spaces round it
            from = line.find_first_not_of(" \t\r", from), to = line.find_last_not_of(" \t\r=", to);
            return from == std::string::npos || to == std::string::npos || to < from ? std::string() : line.substr(from, to - from + 1);
        };
        const size_t is = line.find('=');
        if (is == std::string::npos)
            continue;
        const std::string car = word(0, is), key = word(is + 1, std::string::npos);
        for (int i = 1; i < hal::kTurboSounds; i++)
            if (!car.empty() && key == kSounds[i].key)
                g_chosen[car] = i;
    }
}
void Write()
{
    std::filesystem::path fresh = g_file; // (its folder may have letters that a narrow string has not)
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::trunc);
        for (const auto& [car, n] : g_chosen)
            out << car << " = " << kSounds[n].key << "\n";
        out.flush();
        if (!out)
        {
            Log("turbo sounds: could not write turbo_sounds.ini.new");
            return;
        }
    }
    std::error_code e;
    std::filesystem::rename(fresh, g_file, e);
    if (e)
        Log("turbo sounds: could not write turbo_sounds.ini: error %d", e.value());
}

// (the pages' part numbers are the parts' stages, -1 none)
int ValveOf(const std::string& car, const std::string& turbo, const std::string& exhaust)
{
    static std::map<std::string, int> engines; // (only the pages ask: one thread)
    const auto [it, fresh] = engines.try_emplace(car, 0);
    if (fresh)
        it->second = gt4_engine_of_car(hal::GameString(car.c_str()));
    const auto stage = [](const std::string& s) { return std::clamp(atoi(s.c_str()), 0, 9); };
    return hal::TurboValve(it->second, stage(turbo) * 10 + stage(exhaust));
}

// The preview: made on a thread of its own the first time a car's page is opened
std::mutex g_soundM;
std::vector<float> g_air[hal::kTurboSounds][hal::kVariations]; // 1 the blow-off (one), 2 on the flutters
struct Voice { const std::vector<float>* s = nullptr; size_t at = 0; float loud = 0; } g_voices[2];
bool g_made = false;
int g_asked = 0; // before they were there
int g_next[hal::kTurboSounds]{}; // each press plays another of its variations

// as Extras::Run plays them in a race: a flutter begins with a rush
void Start(int kind)
{
    constexpr float kLoud = 4200; // (of 32768, over the menu's music)
    g_voices[0] = { &g_air[1][0], 0, kLoud * hal::RushOf(kind) };
    g_voices[1] = { kind == 1 ? nullptr : &g_air[kind][g_next[kind]], 0, kLoud * 0.85f };
    g_next[kind] = (g_next[kind] + 1) % hal::kVariations;
}
void Pull(int16_t* out, uint32_t frames) // the mixer's (spu2.cpp)
{
    std::lock_guard lock(g_soundM);
    for (uint32_t i = 0; i < frames; i++)
    {
        float x = 0;
        for (Voice& v : g_voices)
            if (v.s && v.at < v.s->size())
                x += (*v.s)[v.at++] * v.loud;
        out[i * 2] = out[i * 2 + 1] = int16_t(std::clamp(x, -30000.0f, 30000.0f));
    }
}
void Prepare()
{
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread([] {
            std::minstd_rand rng{ 11 };
            std::vector<float> air[hal::kTurboSounds][hal::kVariations];
            for (int kind = 1; kind < hal::kTurboSounds; kind++)
                for (int i = 0; i < (kind == 1 ? 1 : hal::kVariations); i++)
                    air[kind][i] = hal::Air(kind, i, rng), hal::Level(air[kind][i], 2400, 200);
            {
                std::lock_guard lock(g_soundM);
                for (int kind = 1; kind < hal::kTurboSounds; kind++)
                    for (int i = 0; i < hal::kVariations; i++)
                        g_air[kind][i].swap(air[kind][i]);
                g_made = true;
                if (const int kind = std::exchange(g_asked, 0))
                    Start(kind);
            }
            hal::spu2::SetPageSounds(Pull);
        }).detach();
    });
}
void Play(int kind)
{
    Prepare();
    std::lock_guard lock(g_soundM);
    if (g_made)
        Start(kind);
    else
        g_asked = kind;
}
}

int hal::TurboSoundOf(const std::string& car)
{
    std::lock_guard lock(g_m);
    Read();
    const auto it = g_chosen.find(car);
    return it == g_chosen.end() ? int(kTurboAuto) : it->second;
}

const char* hal::TurboSoundCommand(const std::string& what)
{
    static std::string text;
    std::vector<std::string> word;
    for (size_t at = 0; at <= what.size();)
    {
        const size_t end = std::min(what.find('|', at), what.size());
        word.push_back(what.substr(at, end - at)), at = end + 1;
    }
    word.resize(5);
    const auto choice = [&](const std::string& s) { const int n = atoi(s.c_str()); return n >= 0 && n < kTurboSounds ? n : 0; };
    if (word[0] == "can")
        return ValveOf(word[1], word[2], word[3]) >= 0 ? "1" : "";
    if (word[0] == "name")
    {
        const size_t n = strtoul(word[1].c_str(), nullptr, 10);
        return n < kTurboSounds ? kSounds[n].words : "";
    }
    if (word[0] == "get")
        return Prepare(), text = std::to_string(TurboSoundOf(word[1])), text.c_str();
    if (word[0] == "play")
    {
        const int n = choice(word[2]);
        if (const int kind = n ? n : ValveOf(word[1], word[3], word[4]); kind > 0)
            Play(kind);
    }
    if (word[0] == "set" && !word[1].empty())
    {
        const int n = choice(word[2]);
        std::lock_guard lock(g_m);
        Read();
        const auto it = g_chosen.find(word[1]);
        if ((it == g_chosen.end() ? 0 : it->second) != n)
        {
            if (n)
                g_chosen[word[1]] = n;
            else
                g_chosen.erase(it);
            Write(), g_turboSoundsChanged++;
            Log("turbo sounds: %s: %s", word[1].c_str(), kSounds[n].key);
        }
    }
    return "";
}
