#pragma once
// A car's engine sound (sound/engine/<number> and the exhaust's sound/normal0 to 3 and turbo0 to 3): a table of recordings, each
// with the engine speeds it is for, then the recordings, which go to the sound chip's memory. The disc's have tables of 0x100 bytes
// at the most (thirteen recordings), and the two of a car fit in 0x25800 bytes of sound memory; a mod's may have more of both.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace hal
{
constexpr uint32_t kEngineTableMost = 0x1000;    // the room for a table (func_003923D0.cpp's too)
constexpr uint32_t kEngineSamplesMost = 0x80000; // and for a file's recordings: a car has 1 MB for its two

struct EngineBank
{
    uint32_t table = 0, samples = 0; // bytes
};

// The file's start (n bytes of it: the table, or as much as there is) and its size: false when the game can't play it
inline bool ReadEngineBank(const uint8_t* b, size_t n, uint64_t fileSize, EngineBank& bank)
{
    if (n < 0x30 || memcmp(b, "ENGN", 4)) return false;
    const auto u32 = [&](size_t at) { uint32_t v; memcpy(&v, b + at, 4); return v; };
    const uint32_t table = u32(0x14), samples = u32(0x10);
    if (u32(8) != table || table < 0x30 || table > kEngineTableMost || table > n || samples > kEngineSamplesMost || uint64_t(table) + samples > fileSize) return false;
    uint32_t recordings = 0;
    for (size_t list = 0x18; list < 0x28; list += 8) // two lists: how many, and where from the file's start (0: none)
    {
        const uint32_t count = u32(list), at = u32(list + 4);
        if (!count) continue;
        if (at < 0x28 || at > table || count > (table - at) / 16) return false;
        for (uint32_t i = 0; i < count; i++)
            if (u32(at + i * 16 + 12) >= samples) return false; // where the recording starts
        recordings += count;
    }
    if (!recordings) return false;
    bank = { table, samples };
    return true;
}

// Whether a path of the volume is such a file's: "sound/engine/61101", in lower case
inline bool EngineBankPath(const std::string& path)
{
    if (path.rfind("sound/", 0) != 0) return false;
    const size_t slash = path.find('/', 6);
    if (slash == std::string::npos || slash == 6) return false;
    const std::string folder = path.substr(6, slash - 6);
    const std::string kind = folder.substr(0, folder.size() - 1);
    return folder == "engine" || ((kind == "normal" || kind == "turbo") && folder.back() >= '0' && folder.back() <= '3');
}
}
