// Z-tune's random used car lots (random_lots, docs/USED-CARS.md).
//
// Each memory card gets a number of its own, kept in usedcars.ini beside its saves, and the lots mix it into what they show:
// the week's cars (vspec_script.cpp, RandomUsedCars), and each car's paint, mileage, parts and price
// (src/game/override/gamedata/unit_0013B5F8/MCarGarage__makeUsed.cpp, src/game/runtime/used_lots.c). The same card and
// week always give the same cars, so loading again changes nothing; another card gets others.
#include "hal/challenge.h"
#include "hal/used_lots.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <vector>
#include <set>
#include <string>

#include "hal/cheats.h"
#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/low_memory.h"
#include "hal/vspec.h"
#include "hal/vspec_features.h"
#include "host/log.h"

namespace
{
std::mutex g_lock;
std::filesystem::path g_file; // the card whose number g_salt is
uint32_t g_salt = 0;
std::set<std::string> g_rare;
// Bought cars whose parts wait for the car to be built (garage slot -> the model's id and the parts, as 32-bit words): a
// garage record keeps only model, paint and mileage, so these go in the card's file until you first get in the car.
std::map<int, std::vector<uint32_t>> g_bought;

// the card's file, whole: its number and any bought cars' parts (under g_lock)
void Save()
{
    std::string t = "; This card's own mix of used cars (Z-tune's Random used car lots). Delete it for another.\r\n[used]\r\n";
    char b[32];
    snprintf(b, sizeof b, "seed=%08X\r\n", g_salt);
    t += b;
    if (!g_bought.empty())
        t += "; parts of bought cars, fitted when you first get in: garage slot = model, parts\r\n[bought]\r\n";
    for (const auto& [slot, words] : g_bought)
    {
        snprintf(b, sizeof b, "slot%d=", slot);
        t += b;
        for (size_t i = 0; i < words.size(); i++)
        {
            snprintf(b, sizeof b, i ? " %X" : "%X", words[i]);
            t += b;
        }
        t += "\r\n";
    }
    if (!hal::IniWrite(g_file, t.c_str(), CREATE_ALWAYS))
        Log("used lots: %s not written (error %lu)", g_file.string().c_str(), GetLastError());
}

uint32_t Mix(uint64_t v)
{
    v ^= v >> 33;
    v *= 0xFF51AFD7ED558CCDull;
    v ^= v >> 33;
    v *= 0xC4CEB9FE1A85EC53ull;
    return uint32_t(v ^ v >> 33);
}
}

uint32_t hal::UsedLotsSalt()
{
    if (!hal::VspecOn() || !hal::VspecFeature("random_lots") || hal::RunOn()) // (a challenge run's cars are its seed's)
        return 0;
    std::lock_guard guard(g_lock);
    const std::filesystem::path file = hal::CardRoot() / hal::kUsedLotsFile;
    if (g_salt && file == g_file)
        return g_salt;
    const std::string text = hal::IniRead(file);
    g_bought.clear();
    for (size_t at = text.find("\nslot"); at != std::string::npos; at = text.find("\nslot", at + 1))
    {
        char* p = nullptr;
        const int slot = int(strtol(text.c_str() + at + 5, &p, 10));
        if (!p || *p != '=')
            continue;
        std::vector<uint32_t>& words = g_bought[slot];
        for (++p; *p == ' ' || isxdigit((unsigned char)*p);)
            if (*p == ' ')
                ++p;
            else
                words.push_back(strtoul(p, &p, 16));
        if (words.size() < 4 || words.size() % 2)
            g_bought.erase(slot);
    }
    uint32_t salt = 0;
    if (const size_t at = text.find("seed="); at != std::string::npos)
        salt = strtoul(text.c_str() + at + 5, nullptr, 16);
    if (!salt) // a card's first visit: a number of its own
    {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        salt = Mix(uint64_t(t.QuadPart) ^ uint64_t(GetCurrentProcessId()) << 40 ^ GetTickCount64() << 20);
        salt += !salt;
        g_file = file;
        g_salt = salt;
        Save();
    }
    Log("used lots: the card's number is %08X", salt);
    g_file = file;
    g_salt = salt;
    return salt;
}

bool hal::UsedLotsReroll()
{
    if (!hal::UsedLotsSalt())
        return false;
    std::lock_guard guard(g_lock);
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    uint32_t salt = Mix(uint64_t(t.QuadPart) ^ uint64_t(g_salt) << 32 ^ GetTickCount64());
    salt += !salt;
    g_salt = salt;
    g_rare.clear();
    Save();
    Log("used lots: the card's number is now %08X (debug panel)", salt);
    return true;
}

namespace
{
std::atomic<int> g_tunedOdds{ 8 };
}
int hal::UsedLotsTunedOdds() { return g_tunedOdds.load(); }
void hal::UsedLotsSetTunedOdds(int odds) { g_tunedOdds = std::clamp(odds, 1, 64); }
// gt4_used_price's, once a tuned car: what it costs and why
extern "C" void GT4_GAME_ABI gt4_used_priced(int base, int premium, int oldPremium, int gainPermille, int parts)
{
    Log("used lots: tuned car %d Cr + %d Cr for %d parts, +%d.%d%% power (was + %d Cr)", base, premium, parts, gainPermille / 10, gainPermille % 10, oldPremium);
}
// makeUsed's: one car in this many comes with parts
extern "C" int GT4_GAME_ABI gt4_used_tuned_odds(void) { return g_tunedOdds.load(); }

uint32_t hal::UsedLotsHash(uint32_t a, uint32_t b, uint32_t c) { return Mix(uint64_t(a) << 32 ^ uint64_t(b) * 0x9E3779B97F4A7C15ull ^ c); }

void hal::UsedLotsRare(const std::string& label, bool rare)
{
    std::lock_guard guard(g_lock);
    if (rare)
        g_rare.insert(label);
    else
        g_rare.erase(label);
}

// for the lots' list: a car rare enough for the tag
extern "C" int GT4_GAME_ABI gt4_used_rare(const char* label)
{
    std::lock_guard guard(g_lock);
    return label && g_rare.count(label);
}
extern "C" unsigned GT4_GAME_ABI gt4_used_salt(void) { return hal::UsedLotsSalt(); }
// The clipboard's lines in their order (tools/parts_sheet.py prints their names), and a part's grade as GT4's shop calls it
static std::map<std::string, std::string> g_sheet;
static int SheetLine(int kind)
{
    static const int kLines[16][3] = { { 13, 14, 28 }, { 15 }, { 16 }, { 18 }, { 19 }, { 20 }, { 21 }, { 22 }, { 3 }, { 1 }, { 2 }, { 24 }, { 11 }, { 23 }, { 8 }, { 6 } };
    for (int i = 0; i < 16; i++)
        if (std::find(kLines[i], kLines[i] + 3, kind) != kLines[i] + 3)
            return i;
    return -1;
}
static std::string SheetGrade(int kind, int grade)
{
    const auto of = [&](std::initializer_list<const char*> names) { return std::string(grade >= 1 && size_t(grade) <= names.size() ? names.begin()[grade - 1] : "Fitted"); };
    switch (kind)
    {
    case 13: return "Stage " + std::to_string(grade);
    case 14: return "Turbo stage " + std::to_string(grade);
    case 28: return "Supercharger";
    case 19: return of({ "Sports", "Racing" });
    case 20: case 22: return of({ "Sports", "Semi-racing", "Racing" });
    case 21: return of({ "Sports", "Twin-plate", "Triple-plate" });
    case 3: return of({ "Sports", "Semi-racing", "Full custom", "Original" });
    case 1: return "Racing";
    case 24: return of({ "1-way", "1.5-way", "2-way", "Full custom", "AYC" });
    case 11: return of({ "Close", "Super-close", "Full custom" });
    case 23: return "Carbon";
    case 8: return "Stage " + std::to_string(grade);
    case 6: return "Reinforced";
    case 15: case 16: return "Done";
    default: return "Fitted";
    }
}
static void FillSheet(const int* kinds, int count, const std::string& unit, int power0, int power1, int kg0, int kg1)
{
    std::lock_guard guard(g_lock);
    g_sheet.clear();
    for (int i = 0; kinds && i < count && i < 20; i++)
        if (const int line = SheetLine(kinds[i] >> 8); line >= 0)
            g_sheet[std::to_string(line)] = SheetGrade(kinds[i] >> 8, kinds[i] & 0xFF);
    static const bool full = getenv("GT4_PARTS_TEST") != nullptr; // every line written, with its longest words
    if (full)
        for (const int k : { 14 << 8 | 3, 15 << 8 | 1, 16 << 8 | 1, 18 << 8 | 1, 19 << 8 | 2, 20 << 8 | 2, 21 << 8 | 3, 22 << 8 | 2, 3 << 8 | 3, 1 << 8 | 1, 2 << 8 | 1, 24 << 8 | 4, 11 << 8 | 2, 23 << 8 | 1, 8 << 8 | 3, 6 << 8 | 1 })
            g_sheet[std::to_string(SheetLine(k >> 8))] = SheetGrade(k >> 8, k & 0xFF);
    const auto row = [](const std::string& key, int was, int now, const std::string& u) {
        if (was <= 0)
            return;
        g_sheet[key + "0"] = std::to_string(was) + " " + u, g_sheet[key + "1"] = std::to_string(now) + " " + u;
        g_sheet[key + "d"] = now == was ? "None" : (now > was ? "+" : "") + std::to_string(now - was) + " " + u;
    };
    row("p", power0, power1, unit), row("w", kg0, kg1, "kg");
}
const char* hal::UsedLotsSheet(const std::string& what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    const auto it = g_sheet.find(what);
    return (text = it == g_sheet.end() ? "" : it->second).c_str();
}

// A lot's car's Parts window: its power and weight as it left the factory and now, then its parts, by kind and grade,
// one a line ("Stock: 53 HP, 740 kg\nTuned: 61 HP, 740 kg (+8 HP)\n\nRacing Exhaust\nSports Suspension")
extern "C" const char* GT4_GAME_ABI gt4_used_parts_text(const int* kinds, int count, const char* unit, int power0, int power1, int kg0, int kg1)
{
    static const char* const kGrade[] = { "", "Sports", "Semi-racing", "Racing" };
    static const char* const kClutch[] = { "", "Single-plate", "Twin-plate", "Triple-plate" };
    static const char* const kStage[] = { "", "Stage 1", "Stage 2", "Stage 3", "Stage 4" };
    FillSheet(kinds, count, unit ? unit : "", power0, power1, kg0, kg1);
    std::string t;
    for (int i = 0; kinds && i < count && i < 20; i++)
    {
        const int kind = kinds[i] >> 8, grade = kinds[i] & 0xFF;
        const char* const g = grade >= 1 && grade <= 3 ? kGrade[grade] : "";
        const char* const st = grade >= 1 && grade <= 4 ? kStage[grade] : "";
        std::string name;
        switch (kind)
        {
        case 1: name = "Sports Brakes"; break;
        case 2: name = "Brake Controller"; break;
        case 3: name = std::string(g) + " Suspension"; break;
        case 6: name = "Chassis Reinforcement"; break;
        case 8: name = std::string(st) + " Weight Reduction"; break;
        case 11: name = grade == 1 ? "Close Gearbox" : grade == 2 ? "Super-close Gearbox" : "Custom Gearbox"; break;
        case 13: name = std::string(st) + " NA Tuning"; break;
        case 14: name = std::string(st) + " Turbo Kit"; break;
        case 15: name = "Port Polishing"; break;
        case 16: name = "Engine Balancing"; break;
        case 17: name = "Bigger Displacement"; break;
        case 18: name = "Racing Chip"; break;
        case 19: name = std::string(grade >= 2 ? "Racing" : "Sports") + " Intercooler"; break;
        case 20: name = std::string(g) + " Exhaust"; break;
        case 21: name = std::string(grade >= 1 && grade <= 3 ? kClutch[grade] : "") + " Clutch"; break;
        case 22: name = std::string(g) + " Flywheel"; break;
        case 23: name = "Carbon Driveshaft"; break;
        case 24: name = "Limited-slip Diff"; break;
        case 28: name = "Supercharger"; break;
        default: continue;
        }
        if (name[0] == ' ')
            name.erase(0, 1);
        t += t.empty() ? "" : "\n";
        t += name;
    }
    if (!t.empty() && unit && power0 > 0 && kg0 > 0)
    {
        const std::string u = unit;
        std::string change;
        if (power1 != power0)
            change += (power1 > power0 ? "+" : "") + std::to_string(power1 - power0) + " " + u;
        if (kg1 != kg0)
            change += (change.empty() ? "" : ", ") + std::string(kg1 > kg0 ? "+" : "") + std::to_string(kg1 - kg0) + " kg";
        t = "Stock: " + std::to_string(power0) + " " + u + ", " + std::to_string(kg0) + " kg\nTuned: " + std::to_string(power1) + " " + u + ", " +
            std::to_string(kg1) + " kg" + (change.empty() ? "" : "  (" + change + ")") + "\n\n" + t;
    }
    return hal::GameString(t.c_str());
}

// A bought car's parts, kept on the card until the car is first built: words = the model's id, then each part, as low and
// high 32-bit halves.
extern "C" void GT4_GAME_ABI gt4_used_keep(int slot, const unsigned* words, int count)
{
    if (!words || count < 4 || count > 64 || !hal::UsedLotsSalt())
        return;
    std::lock_guard guard(g_lock);
    g_bought[slot].assign(words, words + count);
    Save();
    Log("used lots: bought into garage slot %d with %d parts", slot, count / 2 - 1);
}

// Takes the slot's parts if they are for this model; 0 when there are none
extern "C" int GT4_GAME_ABI gt4_used_take(int slot, unsigned id_lo, unsigned id_hi, unsigned* words, int max)
{
    if (!words || !hal::UsedLotsSalt())
        return 0;
    std::lock_guard guard(g_lock);
    const auto it = g_bought.find(slot);
    if (it == g_bought.end())
        return 0;
    const std::vector<uint32_t> w = it->second;
    if (w[0] != id_lo || w[1] != id_hi) // another car in the slot now: the parts' car was sold before it was driven
    {
        g_bought.erase(it);
        Save();
        return 0;
    }
    const int n = std::min<int>(int(w.size()) - 2, max);
    std::copy(w.begin() + 2, w.begin() + 2 + n, words);
    g_bought.erase(it);
    Save();
    Log("used lots: garage slot %d built with its %d parts", slot, n / 2);
    return n;
}

extern "C" void GT4_GAME_ABI gt4_used_fitted(int kind, int stage, unsigned row, int price)
{
    Log("used lots: fitted kind %d stage %d (row %u, %d Cr.)", kind, stage, row, price);
}
