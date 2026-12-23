#pragma once
// What is kept of a Circuit Experience trial, and how rygar.ini holds it (circuit.cpp).
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace hal::rygar::record
{
// What GT4 keeps of a licence test: the race's record word (func_00430A58: how it was made, the best cup, the last one)
// and the ten best runs (func_004320B8). A trial's are here instead, where the game's own code writes them as in its save
constexpr uint32_t kNoResult = 0xFFF0, kNoTime = 0x157529FF; // (the game's own "none")
enum : uint8_t { kCupGold = 9, kCupSilver = 10, kCupBronze = 11, kCupNone = 15 }; // (the game's own grades)
struct Run
{
    uint32_t time; // ms
    uint16_t year;
    uint8_t month, day, cup;
    uint8_t rest[35]; // the car and its settings, for the ranking's passcode
};
struct Unit
{
    Run runs[10]; // best first
    uint32_t splits[16];
};
static_assert(sizeof(Unit) == 0x1F8);
struct Record
{
    alignas(16) Unit unit;
    uint32_t record;
    int paid; // the best cup paid for: 0 none, 1 bronze, 2 silver, 3 gold, 4 the platinum's car too
};

inline void Clear(Record& k)
{
    memset(&k, 0, sizeof k);
    for (Run& r : k.unit.runs)
        r.time = kNoTime, r.cup = kCupNone;
    std::fill(std::begin(k.unit.splits), std::end(k.unit.splits), kNoTime);
    k.record = kNoResult;
}
inline std::string Hex(const void* from, size_t n)
{
    std::string text;
    char b[4];
    for (size_t i = 0; i < n; i++)
        snprintf(b, sizeof b, "%02X", static_cast<const uint8_t*>(from)[i]), text += b;
    return text;
}
inline bool UnHex(std::string_view text, void* to, size_t n)
{
    if (text.size() != 2 * n)
        return false;
    for (size_t i = 0; i < n; i++)
    {
        const char b[3] = { text[2 * i], text[2 * i + 1], 0 };
        char* end;
        static_cast<uint8_t*>(to)[i] = uint8_t(strtoul(b, &end, 16));
        if (*end)
            return false;
    }
    return true;
}
// rygar.ini [circuit]: <trial> = <cup paid>,<record word>,<the best run's splits>,<run>,<run>...
inline std::string Written(const Record& k)
{
    if (k.record == kNoResult && !k.paid)
        return {};
    char b[24];
    snprintf(b, sizeof b, "%d,%04X,", k.paid, k.record);
    std::string text = b;
    const auto last = std::find_if(std::rbegin(k.unit.splits), std::rend(k.unit.splits), [](uint32_t v) { return v != kNoTime; });
    text += Hex(k.unit.splits, size_t(std::rend(k.unit.splits) - last) * 4);
    for (const Run& r : k.unit.runs)
        if (r.time != kNoTime)
            text += "," + Hex(&r, sizeof r);
    return text;
}
inline bool Understood(const std::string& text, bool lap, Record& k) // lap: a full lap's
{
    std::vector<std::string> parts;
    for (size_t at = 0; at <= text.size();)
    {
        const size_t e = std::min(text.find(',', at), text.size());
        parts.push_back(text.substr(at, e - at));
        at = e + 1;
    }
    if (parts.size() < 3 || parts.size() > 13 || parts[2].size() % 8 || parts[2].size() > 128)
        return false;
    k.paid = atoi(parts[0].c_str());
    k.record = uint32_t(strtoul(parts[1].c_str(), nullptr, 16));
    if (k.paid < 0 || k.paid > (lap ? 4 : 3) || !UnHex(parts[2], k.unit.splits, parts[2].size() / 2))
        return false;
    for (size_t i = 3; i < parts.size(); i++)
        if (!UnHex(parts[i], &k.unit.runs[i - 3], sizeof(Run)) || (i > 3 && k.unit.runs[i - 3].time < k.unit.runs[i - 4].time))
            return false;
    return true;
}
inline int CupOf(const Record& k) { const int c = int(k.record >> 4 & 15); return k.record != kNoResult && c >= kCupGold && c <= kCupBronze ? 12 - c : 0; } // 3 gold .. 1 bronze, 0
}
