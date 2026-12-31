#pragma once
// From GT4 Revisited: engine/gt3r/src/base/bytes.h, src/gt4r/base/types.h and the disc's facts of src/gt4r/disc/disc.h.
// MIT, see ../LICENSE.
//
// Everything copied for campaigns is inside namespace camp, so that GT4R's own names (camp::gt3r, camp::gt4r) stay
// and src/hal/gt4r/compat.h's cut-down gt3r::IniDocument, which mod cars are parsed with, is left alone.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace camp::gt3r {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

using Bytes = std::vector<u8>;
using ByteSpan = std::span<const u8>;

struct FormatError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

template <typename T>
inline T read_le(ByteSpan data, size_t offset) {
    if (offset > data.size() || data.size() - offset < sizeof(T))
        throw FormatError("read past end of buffer");
    T v;
    std::memcpy(&v, data.data() + offset, sizeof(T)); // the hosts are little endian
    return v;
}

inline u16 rd16(ByteSpan d, size_t o) { return read_le<u16>(d, o); }
inline u32 rd32(ByteSpan d, size_t o) { return read_le<u32>(d, o); }
inline u64 rd64(ByteSpan d, size_t o) { return read_le<u64>(d, o); }

inline bool has_magic(ByteSpan d, const char* magic) {
    size_t n = std::strlen(magic);
    return d.size() >= n && std::memcmp(d.data(), magic, n) == 0;
}

} // namespace camp::gt3r

namespace camp::gt4r {

using gt3r::Bytes;
using gt3r::ByteSpan;
using gt3r::FormatError;
using gt3r::rd16;
using gt3r::rd32;
using gt3r::s16;
using gt3r::s32;
using gt3r::s64;
using gt3r::u16;
using gt3r::u32;
using gt3r::u64;
using gt3r::u8;

// The most cars a race can hold and the opponents beside the player.
constexpr int kMaxRaceCars = 32;
constexpr int kMaxOpponents = kMaxRaceCars - 1;

enum class Game : u8 {
    GT4,      // Gran Turismo 4
    Prologue, // Gran Turismo 4 Prologue
};
enum class DiscMod : u8 { None, SpecII };

// What the campaign code needs to know of the open disc. The catalog fills it in.
struct DiscInfo {
    std::string serial;  // "SCUS_973.28" from SYSTEM.CNF BOOT2
    std::string version; // SYSTEM.CNF VER, "1.01"
    Game game = Game::GT4;
    DiscMod mod = DiscMod::None;
    std::string digest;          // 16 hex digits of SHA-256 over CORE.GT4 and the volumes' indexes
    std::string key;             // the serial as "SCUS-97328"
    std::string region = "us";   // "us", "uk", "jp", "kr", "cn", "tw"
    std::string language = "US"; // the menus' language it starts in
};

} // namespace camp::gt4r
