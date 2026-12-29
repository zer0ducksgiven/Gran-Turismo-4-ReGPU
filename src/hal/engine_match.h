#pragma once
// Which simulated engine a car has (engine_synth.cpp): by the maker's name for it where that is known to be a good match, or
// else by what GT4's own tables say of it (its layout, size and turbo), so that added cars have one too. Include after
// firing-order.cpp and vspec_engines.h.
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "hal/engine_gears.h"

namespace hal
{
enum { kAsMade, kNone, kTurbo, kBlower }; // what the engine breathes through; kAsMade: Firing Order's own
// Engines that Firing Order has not: made from the ones it has
enum { kThree = 101, kTwin, kSingle, kThreeRotor, kV16, kViper, kSmoothV8 };

struct EngineChoice
{
    int engine = 0;   // Firing Order's (from 1, as its --list has them) or one of the above. 0: none, GT4's sound stays
    float litres = 0; // 0: as Firing Order has it
    int air = kAsMade;
    bool race = false, open = false, old = false; // a race car; its engine has no silencer to begin with; an old, simple engine
    bool tuned = false; // a road car, but a tuner's: its turbo is not as a factory fits one
    float gears = 0; // how much its gearbox whines (engine_gears.h)
    unsigned seed = 1; // tells one car from another
    unsigned own = 0; // tells one car's pipes from another's; 0: as Firing Order has them
    std::string_view code; // from the static kEngines table, empty for an unnamed engine
};

struct CodeMatch { int engine; float litres; int air; const char* codes; };
inline constexpr CodeMatch kCodeMatches[] = {
    { 1, 0, kAsMade, "L48|L46|DZ 302|Chevrolet 327|LS6|LT1|LT4|L98|426 Hemi|440 Magnum|440 Six Pack|Chrysler 440 RB|390 FE|427 FE|289 HiPo K-code|302 Windsor|Pontiac 389" },
    { 8, 2.0f, kAsMade, "RB20DET|RB20DET-R" },
    { 8, 2.5f, kAsMade, "RB25DET|1JZ-GTE" },
    { 8, 2.6f, kAsMade, "RB26DETT|RB-X GT2" },
    { 8, 3.0f, kAsMade, "2JZ-GTE|7M-GTEU" },
    { 8, 2.0f, kNone, "S20|G7" },
    { 8, 2.5f, kNone, "RB25DE|L24" },
    { 8, 3.0f, kNone, "2JZ-GE|L28E" },
    { 11, 0, kAsMade, "EJ20|EJ207|EJ208|EJ20G|EJ20K|EJ20R|EJ20Y|EJ22G" },
    { 12, 0, kTurbo, "13B-REW|13B-T" },
    { 12, 0, kAsMade, "13B-MSP" },
    { 24, 0, kAsMade, "R26B" },
    { 26, 0, kAsMade, "VQ35DE" },
    { 26, 3.0f, kAsMade, "VQ30DD" },
};
// V8s whose crank is flat: a howl and no burble
inline constexpr const char* kFlatV8 = "Type 918|VRH35|VRH35Z|VRH35L|R36V|R32V|P60B40|Opel DTM V8|GT108B";
// ... and those of Europe and Japan, smoother than America's
inline constexpr const char* kSmoothV8s = "BBK|BCY|M113 E50|M113 E55|M113K|M119HL|M155|AJ33S|AJ26S|AJ-V8|Marek V8|Rover V8|3UZ-FE|VK45DE|91E|SHO V8";
// Cars that GT4 gives no layout for
struct LayoutOf { const char* car; const char* layout; float litres; };
inline constexpr LayoutOf kLayouts[] = {
    { "gt40_race_69", "V8", 4.9f }, { "spoon_fit_03", "L4", 1.5f }, { "zonda_race_00", "V12", 7 }, { "mazda6_tmv_n1_01", "L4", 2.3f },
    { "fairlady_z_aero_02", "V6", 3.5f }, { "spoon_integra_r_99", "L4", 1.8f }, { "panoz_esperante_race_98", "V8", 6 }, { "nismo_fairlady_z_ztune_03", "V6", 3.5f },
    { "trueno_gt_apex_shigeno_00", "L4", 1.6f }, { "cz3_tar_wrc_01", "L4", 2 }, { "xj220_gt_race_92", "V6", 3.5f }, { "pajero_parisdakar_rally_85", "L4", 2.6f },
    { "mm_r_tmv_01", "L4", 1.4f }, { "mtr_gmv_04", "V6", 3 }, { "rsc_tmv_01", "L4", 2 }, { "mazdaspeed_6_05", "L4", 2.3f }, { "gtr_concept_tmv_01", "V6", 3.5f },
    { "mazda_suv_concept_05", "L4", 2.3f }, { "zz2_00", "L6", 2.6f }, { "impreza_wrc_01", "Boxer4", 2 }, { "impreza_wrc_03", "Boxer4", 2 }, { "impreza_wrc_prot_01", "Boxer4", 2 },
};

// Road cars that tuners built
inline constexpr std::string_view kTuners = "mines_r34_00 mines_evo6_00 murao_rx7_03 rx7_rsr_97 stream_z_04 amuse_carbonr_04 amuse_s2000_gt1_04 blitz_r34_d1_04 hks_d1_silvia_04 "
    "nismo270r_94 nismo400r_96 hpa_golf_r32_04 r32_gtr_stune_00 r34_gtr_rtune_99 gs300_vertex_us_00 toms_chaser_00 falken_gtr_nur_04 motul_pitwork_z_04 btr_86 ctr_87 ctr2_96 "
    "amuse_s2000_04 amuse_s2000_circuit_04 arist_v300_vertex_00 mugen_s2000_00 opera_s2000_04 opera_z_04 spoon_civic_00 spoon_integra_r_99 spoon_s2000_00 "
    "nismo_fairlady_z_ztune_03 trd_celica_sportm_00 trial_celica_ss2_03 trueno_gt_apex_shigeno_00";

inline bool InList(std::string_view list, std::string_view word, char between)
{
    if (word.empty())
        return false;
    for (size_t at = 0; at <= list.size();)
    {
        const size_t end = std::min(list.find(between, at), list.size());
        if (list.substr(at, end - at) == word)
            return true;
        at = end + 1;
    }
    return false;
}

// Cars with all wheels driven whose engine is not in front: GT4's tables tell which wheels are driven, and take the rest for granted
inline constexpr std::string_view kAmidships = "_205_t16_85 _205_t16_rally_85 _205_t16_wrc_ev2_86 delta_s4_wrc_85 rs200_84 rs200_rally_85 escudo_pikespeak_98", kInTheTail = "ctr2_96";
// How far behind the car's middle its engine sits, m, where GT4 has it wrong (as in gt4_engine_eye); else 0
inline float EngineBackOf(std::string_view car) { return InList(kAmidships, car, ' ') ? 0.7f : InList(kInTheTail, car, ' ') ? 1.7f : 0; }

// car: its label; the rest as GT4's tables write them ("L4", "1994cc", "DOHC", "TURBO"); top: its rev limit
inline EngineChoice ChooseEngine(std::string_view car, std::string layout, const std::string& size, const std::string& valves, const std::string& breath, bool race, int top)
{
    EngineChoice c;
    c.race = race, c.tuned = InList(kTuners, car, ' '), c.gears = GearWhine(car, race), c.seed = 2166136261u;
    for (const char ch : car)
        c.seed = (c.seed ^ uint8_t(ch)) * 16777619u;
    c.seed |= 1;
    auto& code = c.code;
    for (const CarEngine& e : kEngines)
        if (InList(e.cars, car, ' '))
            code = e.code;
    for (const CodeMatch& m : kCodeMatches)
        if (InList(m.codes, code, '|'))
        {
            c.engine = m.engine, c.litres = m.litres, c.air = m.air, c.open = m.engine == 24;
            if (m.engine == 26 && breath.rfind("TU", 0) == 0) // (a tuner's, with a turbo and more litres)
                c.air = kTurbo, c.litres = std::atof(size.c_str()) > 0 ? float(std::atof(size.c_str())) / 1000 : m.litres;
            return c;
        }
    if (car == "nike_one_04") // (no engine that burns anything)
        return c;
    c.own = c.seed;
    c.litres = float(std::atof(size.c_str())) / 1000; // ("- cc": 0)
    for (const LayoutOf& l : kLayouts)
        if (car == l.car)
            layout = l.layout, c.litres = c.litres > 0 ? c.litres : l.litres;
    const bool turbo = breath.rfind("TU", 0) == 0, blower = breath.rfind("Super", 0) == 0; // ("TUBRO" too)
    c.air = turbo ? kTurbo : blower ? kBlower : kNone;
    if (car == "formula_gran_turismo_04" || car == "gsx_r_4_tmv_01")
        c.engine = car[0] == 'f' ? 6 : 14, c.litres = car[0] == 'f' ? 3.0f : 1.3f, c.air = kNone, c.open = car[0] == 'f';
    else if (layout.rfind("Rot", 0) == 0) // ("Rotar2" too)
    {
        const char n = layout.back();
        c.engine = n == '4' ? 24 : n == '3' ? kThreeRotor : 12, c.litres = n == '3' ? 1.96f : 0, c.open = n == '4';
        if (n == '2' && size.find("491") != std::string::npos)
            c.litres = 0.98f;
    }
    else
    {
        const size_t digit = layout.find_first_of("0123456789");
        const int n = digit == std::string::npos ? 0 : std::atoi(layout.c_str() + digit);
        const bool flat = layout.rfind("Boxer", 0) == 0, vee = layout[0] == 'V' || layout[0] == 'W';
        if (flat)
            c.engine = n >= 6 ? 7 : n == 4 ? (turbo ? 11 : 23) : kTwin;
        else if (n >= 16)
            c.engine = kV16, c.open = race;
        else if (n == 12)
            c.engine = c.litres > 20 ? 18 : race ? 25 : 5, c.open = race;
        else if (n == 10)
            c.engine = InList("EWB|EWC", code, '|') ? kViper : race ? 6 : 4, c.open = c.engine == 6;
        else if (n == 8)
        {
            const bool audi = car.find("quattro") != std::string_view::npos || car.find("laviolette") != std::string_view::npos;
            const bool flatCrank = InList(kFlatV8, code, '|') || (race && code.empty() && (turbo || car.find("dtm") != std::string_view::npos || car == "clk_race_00"));
            c.engine = flatCrank ? 3 : audi || InList(kSmoothV8s, code, '|') ? kSmoothV8 : 1;
        }
        else if (n == 6)
            c.engine = vee ? 26 : 8;
        else if (n == 5)
            c.engine = 9;
        else if (n == 3)
            c.engine = kThree;
        else if (n == 2)
            c.engine = kTwin;
        else if (n == 1)
            c.engine = kSingle;
        else // (a four, or it does not say)
            c.engine = code == "M47D20TU2" ? 20 : turbo ? 22 : 10;
        c.old = valves == "OHV" || valves == "SV" || (n <= 4 && valves == "SOHC" && top < 6300);
        if (c.engine == 20)
            c.air = kAsMade;
    }
    return c;
}

// all: Firing Order's engines
inline EngineSpec DescribeEngine(const EngineChoice& c, const std::vector<EngineSpec>& all)
{
    const auto from = [&](int engine) { return all.at(size_t(engine) - 1); };
    const auto pipes = [](EngineSpec& s, double length, double spread) { // each cylinder's, about a length
        static const double off[8] = { 0, 0.7, -0.6, 1, -0.9, 0.4, -0.3, 0.85 };
        for (size_t i = 0; i < s.cyl.size(); i++)
            s.cyl[i].headerLen = length * (1 + spread * off[i % 8]), s.cyl[i].header = -1;
    };
    EngineSpec s;
    switch (c.engine)
    {
    case kThree: // fires every 240 degrees: the four's pipes, a beat short
        s = from(c.air == kTurbo ? 22 : 10), s.name = "Three";
        s.cyl = layout(even(3), { 0 }, { 0.40, 0.44, 0.37 });
        s.litres = 1.0, s.inertia = 0.07, s.burnVar = 0.05, s.crackle = 0.25;
        break;
    case kTwin: // small, side by side or flat: both fire a turn apart
        s = from(10), s.name = "Small Twin";
        s.cyl = layout(even(2), { 0 }, { 0.42, 0.50 });
        s.litres = 0.5, s.inertia = 0.05, s.burnVar = 0.09, s.mechLevel = 0.30, s.inLevel = 0.45, s.compression = 8.5, s.crackle = 0.15;
        s.exhaust = { { 0.9, 0.034, 5000, 0.95 }, { 0.40, 0.095, 2600, 0.92 }, { 0.35, 0.030, 6000, 0.96 } };
        s.headerDia = 0.030, s.block = { { 950, 2100, 3900 } };
        break;
    case kSingle:
        s = from(10), s.name = "Single";
        s.cyl = layout(even(1), { 0 }, { 0.50 });
        s.litres = 0.4, s.inertia = 0.08, s.burnVar = 0.10, s.mechLevel = 0.32, s.inLevel = 0.35, s.compression = 7, s.crackle = 0.1;
        s.exhaust = { { 0.6, 0.034, 5000, 0.95 }, { 0.35, 0.090, 2400, 0.92 }, { 0.30, 0.030, 6000, 0.96 } };
        s.headerDia = 0.032;
        break;
    case kThreeRotor: // the four-rotor's, with its rotors a third of a turn apart
        s = from(24), s.name = "3-Rotor Wankel";
        s.cyl.clear();
        for (int r = 0; r < 3; r++)
            for (int f = 0; f < 3; f++)
                s.cyl.push_back({ r * 120.0 + f * 360.0, 0, r == 1 ? 0.62 : r ? 0.55 : 0.58, r });
        std::sort(s.cyl.begin(), s.cyl.end(), [](const CylSpec& a, const CylSpec& b) { return a.header < b.header; });
        s.steep = 1.25, s.exNoise = 1.2, s.redline = 8500;
        break;
    case kV16:
        s = from(5), s.name = "V16";
        s.cyl = layout(even(16), { 0, 1 }, { 0.52, 0.55, 0.50, 0.56, 0.53, 0.57, 0.51, 0.54 });
        s.litres = 6;
        break;
    case kViper: // an even bank each, but the banks 90 degrees apart: ten beats in pairs
        s = from(4), s.name = "Uneven V10";
        for (size_t i = 0; i < s.cyl.size(); i++)
            s.cyl[i].fireDeg = double(i / 2) * 144 + (i % 2 ? 90 : 0);
        pipes(s, 0.70, 0.10);
        s.litres = 8, s.boreStroke = 1.03, s.compression = 9.6, s.idle = 700, s.redline = 6000, s.inertia = 0.36, s.evo = 119, s.evc = 383, s.ivo = 339, s.ivc = 598;
        s.headerDia = 0.046, s.exhaust = { { 1.4, 0.072, 8000, 0.97 }, { 0.50, 0.150, 2700, 0.93 }, { 0.6, 0.066, 8000, 0.97 } };
        s.steep = 0.95, s.crossMix = 0.15, s.crackle = 0.4;
        break;
    case kSmoothV8: // the muscle car's beat, evened out by pipes of a length and a wide open crossover
        s = from(1), s.name = "Smooth V8";
        pipes(s, 0.60, 0.05);
        s.litres = 4.4, s.compression = 10.8, s.inertia = 0.28, s.evo = 124, s.evc = 380, s.ivo = 342, s.ivc = 594, s.burnVar = 0.035;
        s.crossMix = 0.75, s.steep = 0.95, s.crackle = 0.25, s.block = { { 950, 2100, 3900 } };
        break;
    default: s = from(c.engine);
    }
    if (c.air == kNone)
        s.blown = Blown::None, s.boostBar = 0, s.bov = Valve::None;
    else if (c.air == kTurbo && s.blown != Blown::Turbo)
        s.blown = Blown::Turbo, s.boostBar = 0.7, s.spool = 0.8, s.whistle = 0.9, s.bov = Valve::BlowOff;
    else if (c.air == kBlower)
        s.blown = Blown::Roots, s.boostBar = 0.5, s.whistle = 0.6, s.bov = Valve::None;
    if (c.own && c.litres > 0)
    {
        // Pipes, runners and plenum go with the engine's size; a small one's exhaust is thin
        const double k = std::clamp(c.litres / s.litres, 0.2, 5.0), wide = std::clamp(std::pow(k, 0.4), 0.55, 1.5);
        s.litres = c.litres, s.headerDia *= wide, s.plenum *= k, s.inertia *= k;
        for (PipeSpec& q : s.exhaust)
            q.dia *= wide;
    }
    else if (c.litres > 0)
        s.litres = c.litres;
    if (c.old) // carburettors that roar and no two charges alike
        s.compression = std::min(s.compression, 8.8), s.burnVar = std::max(s.burnVar, 0.07), s.inLevel *= 1.15, s.breath = std::min(s.breath, 0.95);
    if (c.own)
    {
        // No two makers bend their pipes alike: a little of that, always the same for a car
        unsigned h = c.own;
        const auto some = [&](double most) { h ^= h << 13, h ^= h >> 17, h ^= h << 5; return 1 + most * (double(h % 2001) / 1000 - 1); };
        for (CylSpec& q : s.cyl)
            if (q.header < 0)
                q.headerLen *= some(0.08);
        for (PipeSpec& q : s.exhaust)
            q.len *= some(0.14);
        s.runnerLen *= some(0.1), s.ductLen *= some(0.15);
        for (double& hz : s.block)
            hz *= some(0.08);
    }
    return s;
}
}
