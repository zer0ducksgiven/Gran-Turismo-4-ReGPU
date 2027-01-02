#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

// The renderer's pipelines by their keys, and which of them a start of the game makes before anything is drawn.
// Bits 0-18 are the state (PsoKey: blend, depth test, depth write, colour mask), 19-23 the PLAIN shader's kind, then:
constexpr uint32_t kPlainShift = 19;         // 1 plain, 2 filtered, 4 repeated, 8 from a render target, 16 with TEST.DATE as well (PsoFast)
constexpr uint32_t kNativeBit = 1u << 24;    // a native shape (src/native); its culling is in the two bits above
constexpr uint32_t kNoTestBit = 1u << 27;    // the alpha test left out of the shader (it passes); with no kind: depths alone (DepthFirst)
constexpr uint32_t kSharpBit = 1u << 28;     // sharp_textures' sampling
constexpr uint32_t kQuickBit = kSharpBit;    // with quick_shading, never with sharp_textures: the quick shader (QUICK, PsoWays::quick)
constexpr uint32_t kMergedBit = 1u << 29;    // the merged shapes' vertex shader (GT4_SHAPE_MERGE)
constexpr uint32_t kMsaaBit = 1u << 30;      // into an MSAA target (MsaaSamples)
constexpr uint32_t kInstancedBit = 1u << 31; // the shapes of a run in one call, each with its number (GT4_SHAPE_INDIRECT)

// Shapes with shaders of their own have both of those bits, which no draw does: a car body with a livery on it (LIVERY), and
// with culling 3, which there is not, a cockpit's part in the sun, drawn from both sides (SUNNY: cabin_sun.inl)
constexpr uint32_t kOwnBits = kMergedBit | kInstancedBit;
constexpr uint32_t kSunBits = kOwnBits | 3u << 25;
inline bool OwnShaders(uint32_t key) { return key & kNativeBit && (key & kOwnBits) == kOwnBits; }
inline bool SunShaders(uint32_t key) { return OwnShaders(key) && (key & kSunBits) == kSunBits; }

// what decides which pipeline a draw takes, the same for a whole run of the game
struct PsoWays
{
    int merge = 0;         // GT4_PS_MERGE: 0 each kind its shader, 1 the plain kinds share one, 2 the alpha test's as well
    bool instanced = true; // GT4_SHAPE_INDIRECT
    bool sharp = false;    // sharp_textures
    bool msaa = false;     // msaa
    bool quick = false;    // quick_shading (not with sharp)
};

// The pipeline a draw takes: its key with the kinds that share a shader (GT4_PS_MERGE) made one. PsoFast draws by it and
// PsoKeysFor makes by it, so the two cannot part
inline uint32_t PsoDrawn(uint32_t key, int merge, bool quick = false)
{
    uint32_t kinds = key >> kPlainShift & 31;
    if (!kinds)
        return key;
    if (quick && OwnShaders(key)) // (liveries and interiors have no quick shader: the bit would ask for their SHARP one)
        key &= ~kQuickBit;
    if (quick && key & kQuickBit) // (where the GPU is what a picture waits for: its clamps are constants, the alpha test is not merged)
        return kinds < 8 ? key & ~(4u << kPlainShift) : key;
    if (merge && kinds < 8)
        kinds = key & kSharpBit ? kinds & 3 : 1;
    if (merge >= 2)
        key &= ~kNoTestBit;
    return (key & ~(31u << kPlainShift)) | kinds << kPlainShift;
}

// The pixel shader of g_plainPs's place v (PsoFast's kinds, 32 for native shapes, 64 without the alpha test, 128 sharp),
// as Compile takes it; empty: no such one
inline std::string PlainEntry(uint32_t v, bool quick = false)
{
    const uint32_t kinds = v & 31, more = v >> 5;
    std::string e;
    switch (kinds)
    {
    case 1: e = "ps:PLAIN"; break;
    case 3: e = "ps:PLAIN,FILTERED"; break;
    case 5: e = "ps:PLAIN,REPEATED"; break;
    case 7: e = "ps:PLAIN,FILTERED,REPEATED"; break;
    case 9: e = "ps:PLAIN,TARGET"; break;
    case 11: e = "ps:PLAIN,TARGET,GLARE"; break;
    case 13: e = "ps:PLAIN,TARGET,CURVED"; break;
    case 15: e = "ps:PLAIN,TARGET,GLARE,CURVED"; break;
    case 17: e = "ps:PLAIN,TARGET,LEAN"; break;
    case 19: e = "ps:PLAIN,TARGET,GLARE,LEAN"; break;
    case 21: e = "ps:PLAIN,TARGET,CURVED,LEAN"; break;
    case 23: e = "ps:PLAIN,TARGET,GLARE,CURVED,LEAN"; break;
    case 25: e = "ps:PLAIN,TARGET,DATED"; break;
    default: return {};
    }
    quick = quick && more & 4;
    if (quick ? kinds > 3 && kinds != 9 : ((more & 2) && !(more & 1)) || ((more & 6) && kinds > 7)) // (sharp: also the triangles of shapes VU1 clipped)
        return {};
    if (!quick && (more & 4) && kinds != 3 && kinds != 7) // (the bilinear ones, sharp)
        return {};
    if (more & 1)
        e += ",NATIVE";
    if (more & 4)
        e += quick ? ",QUICK" : ",SHARP";
    if (more & 2)
        e += ",NOTEST";
    return e;
}
// a key's place in g_plainPs; 0: the shader for everything (or none)
inline uint32_t PlainOf(uint32_t key)
{
    const uint32_t kinds = key >> kPlainShift & 31;
    return kinds ? kinds | (key >> 24 & 1) << 5 | (key >> 27 & 1) << 6 | (key >> 28 & 1) << 7 : 0;
}

// The plain pixel shader of a shape with shaders of its own (OwnShaders), as Compile takes it; empty: the full one does it
inline std::string OwnPlainEntry(uint32_t key)
{
    const uint32_t kinds = key >> kPlainShift & 31;
    if (OwnShaders(key) && !SunShaders(key) && (kinds == 9 || kinds == 25)) // (GT4's reflection over a body: a target's picture, by the target's alpha. The
        return std::string("ps:PLAIN,TARGET") + (kinds == 25 ? ",DATED" : "") + ",NATIVE,LIVERY" + (key & kNoTestBit ? ",NOTEST" : ""); // full shader took half a scratched car's time there)
    if (!OwnShaders(key) || !(kinds & 1) || kinds > 7)
        return {};
    return std::string("ps:PLAIN") + (kinds & 2 ? ",FILTERED" : "") + (kinds & 4 ? ",REPEATED" : "") +
        (SunShaders(key) ? ",NATIVE,SUNNY" : ",NATIVE,LIVERY") + (key & kSharpBit ? ",SHARP" : "") + (key & kNoTestBit ? ",NOTEST" : "");
}

// The pipelines to make at boot for the draws those keys were seen in (any version's, kKnownPsos and the cache file's), as a
// game with these ways draws them
inline std::set<uint32_t> PsoKeysFor(const std::vector<uint32_t>& seen, const PsoWays& ways)
{
    std::set<uint32_t> all;
    for (uint32_t k : seen)
    {
        if ((k & kMsaaBit && !ways.msaa) || (k & kSharpBit && !ways.sharp && !ways.quick))
            continue;
        if (const uint32_t was = k >> kPlainShift & 31; ways.quick && (k & kNativeBit || PlainOf(k)) && !OwnShaders(k) && (was < 8 || was == 9) && k >> 15 & 15 && (was || !(k & kNoTestBit)))
            for (const uint32_t kind : { was == 9 ? 9u : 1u, was == 9 ? 9u : 3u })
                for (const uint32_t test : { 0u, kNoTestBit })
                    if (!test || (k >> 14 & 1))
                        all.insert((((k | test) & ~(31u << kPlainShift | kMergedBit)) | kind << kPlainShift | kQuickBit | (ways.instanced && k & kNativeBit ? kInstancedBit : 0u)) & ~(ways.instanced && k & kNativeBit ? 0u : kInstancedBit));
        if (ways.quick && k & kQuickBit)
            continue;
        k = PsoDrawn(k, ways.merge);
        if (k & kNativeBit && !(k & kMergedBit))
        {
            // (sslight's ground, depths alone, is drawn a shape at a time either way — both with the general shader and
            // with kNoTestBit's null pixel shader, while DepthFirst uses the instanced kNoTestBit variant)
            const bool depthsOnly = !(k >> 15 & 15) && !(k >> kPlainShift & 31);
            const bool ground = depthsOnly && !(k & kNoTestBit);
            if (ways.instanced && depthsOnly && (k & kNoTestBit))
                all.insert(k & ~kInstancedBit);
            k = ways.instanced && !ground ? k | kInstancedBit : k & ~kInstancedBit;
        }
        const uint32_t v = PlainOf(k), kinds = k >> kPlainShift & 31;
        if (v && PlainEntry(v, ways.quick).empty())
            continue;
        all.insert(k);
        const auto too = [&](uint32_t kind, uint32_t more = 0) { all.insert(PsoDrawn((k & ~(31u << kPlainShift)) | kind << kPlainShift | more, ways.merge)); };
        // (a state is drawn both ways: which one hangs on the texture, the fog or the settings, so a list has seen but one)
        if (kinds >= 17 && kinds <= 23)
            too(kinds - 8); // (LEAN, and not: clarity off, or more than a sample a pixel)
        const bool depths = k & kNoTestBit && !kinds, general = k & kNativeBit && !kinds && k >> 15 & 15 && !depths;
        if (general)
            too(1);
        if (ways.sharp && k & kNativeBit && (kinds == 1 || general))
            for (const uint32_t bilinear : { 3u, 7u })
                too(bilinear, kSharpBit);
        if (ways.sharp && !(k & kNativeBit) && kinds && kinds < 8 && (k >> 12 & 3) >= 2 && k >> 15 & 15) // (the world's triangles, depth-tested)
            for (const uint32_t bilinear : { 3u, 7u })
                too(bilinear, kSharpBit);
    }
    if (ways.msaa)
        for (const uint32_t k : std::set<uint32_t>(all))
            if (const uint32_t kinds = k >> kPlainShift & 31; kinds < 8 || kinds == 9 || kinds == 25) // (not the passes over a whole picture, but for those known)
                all.insert(k | kMsaaBit);
    return all;
}

// pipelines seen in test runs (menus, races, replays): made at boot even with no cache file.
// Told as they were seen: which pipelines they come to with this version's settings and switches is PsoKeysFor's to say, so a
// new way of drawing the same things goes there and needs no new keys here
inline constexpr uint32_t kKnownPsos[] = {
    0x0007E000, 0x0007D000, 0x0007A158, 0x00079164, 0x00079000, 0x00045000, 0x00042000, 0x00041000, 0x0003E144, 0x0003A344,
    0x0003A144, 0x00039364, 0x00039348, 0x00039344, 0x00039000, 0x00005000, 0x00001000, 0x0003E344, 0x0003E000, 0x00039368,
    0x0007E144, 0x0007A144, 0x0007A000, 0x000795A9, 0x00079158, 0x00079148, 0x00042144, 0x00041144, 0x0003D000, 0x0003A148,
    0x00039168, 0x00039164, 0x00039144, 0x00021364, 0x00011364, 0x00009364, 0x00005144, 0x0007A168, 0x000791A8, 0x00079188,
    0x0003A000, 0x0003A348, 0x00039321, 0x000415A9, 0x00041188, 0x0003A158,
    // the native shapes' and the later menus' (cold starts of nine courses, the World Map, a used car lot, the garage and Arcade)
    0x00041588, 0x00079558, 0x00079588, 0x000795A8, 0x0007A958, 0x03039348, 0x0303A144, 0x0303A148, 0x0303A344, 0x0303A348,
    0x0303E000, 0x0303E144, 0x0303E344, 0x03042000, 0x03079148, 0x0307A144, 0x0307A158, 0x0307A168, 0x0307A958, 0x0307E000,
    0x0307E144, 0x0B006000,
    // seen in the caches and logs of every copy played or tested up to 0.10.2 (142 of them, 2026-12-24)
    0x00006000, 0x00039121, 0x00039300, 0x00039336, 0x00039362, 0x000393A4, 0x00039758, 0x0003A342, 0x0003A358, 0x0003E342,
    0x00041148, 0x00041158, 0x00079100, 0x00079144, 0x00079154, 0x0007A148, 0x03006000, 0x03039144, 0x0303A000, 0x0303A158,
    0x0303A358, 0x03041144, 0x03042144, 0x0307A000, 0x0307A164,
    // and the PLAIN versions (PsoFast), which no list or cache kept: each start of the game made them again as they were first drawn
    0x00085000, 0x00091364, 0x000B9000, 0x000B9144, 0x000B9300, 0x000B9321, 0x000B9336, 0x000B9344, 0x000B9348, 0x000B9362,
    0x000B9364, 0x000B93A4, 0x000BA000, 0x000BA144, 0x000BA148, 0x000BA158, 0x000BA342, 0x000BA344, 0x000BA348, 0x000BE000,
    0x000BE144, 0x000BE344, 0x000C1000, 0x000C2000, 0x000C2144, 0x000C5000, 0x000F9000, 0x000F9144, 0x000F9164, 0x000FA000,
    0x000FA144, 0x000FA148, 0x000FA158, 0x000FA168, 0x000FE000, 0x000FE144, 0x00481000, 0x00485000, 0x00485144, 0x004B9000,
    0x004B9144, 0x004B9300, 0x004B9336, 0x004B9344, 0x004B9364, 0x004B9368, 0x004BA000, 0x004BA144, 0x004BA148, 0x004BA342,
    0x004BE000, 0x004BE342, 0x004C1000, 0x004C1144, 0x004C1148, 0x004C1158, 0x004F9000, 0x004F9164, 0x004FA000, 0x004FA144,
    0x004FA158, 0x004FD000, 0x004FE000, 0x004FE144, 0x005F9558, 0x006B9000, 0x00889364, 0x00891364, 0x008B9000, 0x008B9144,
    0x008B9164, 0x008B9364, 0x008B9368, 0x008BA000, 0x008BA344, 0x008F9000, 0x008F9154, 0x008F9158, 0x008FA000, 0x008FA144,
    0x009F9558, 0x00AB9000, 0x00ABA000, 0x00BB9758, 0x00CC2000, 0x00CF9100, 0x00CFA158, 0x00CFA958, 0x030BA344, 0x030BE000,
    0x030BE344, 0x030FA000, 0x030FA144, 0x030FE000, 0x030FE144, 0x034BA144, 0x034FA158, 0x034FE000, 0x034FE144, 0x03CC2000,
    0x03CFA000, 0x03CFA158, 0x03CFA958, 0x0B0B9144, 0x0B0B9348, 0x0B0BA144, 0x0B0BA148, 0x0B0BA158, 0x0B0BA344, 0x0B0BA348,
    0x0B0BA358, 0x0B0BE000, 0x0B0BE144, 0x0B0BE344, 0x0B0C1144, 0x0B0C2000, 0x0B0C2144, 0x0B0F9148, 0x0B0FA144, 0x0B0FA158,
    0x0B0FA168, 0x0B0FE000, 0x0B0FE144,
    // (the reflections' second pass, the larger alpha: GT4_REFLECT_DIRECT)
    0x034C2800, 0x004C2800,
    // (in caches kept since)
    0x00005148, 0x000095A9, 0x000115A9, 0x00039158, 0x000395A9,
    // the cockpit view and a livery (kOwnBits)
    0xA107A144, 0xA107E000, 0xA107E144, 0xA503A144, 0xA503A148, 0xA503E144, 0xA5042000, 0xA507A158, 0xA507E000, 0xA507E144,
    0xA9006000, 0xAB006000, 0xAD006000,
    // (its cabin in the sun, kSunBits, and what else is drawn with it: driven by day and by night, 2026-12-26)
    0xA303A144, 0xA303E144, 0xA3042000, 0xA307A144, 0xA307A158, 0xA307E000, 0xA307E144, 0xA707E000, 0xAF006000,
    0x8107A000, 0x8107A144, 0x8107A148, 0x8107A158, 0x8107E000, 0x8107E144, 0x8503E000, 0x8507E000, 0x89006000, 0x8D006000,
    0x814FA158, 0x814FE000, 0x000FD000,
    // (and its glass)
    0x8103A158, 0x8103E000, 0xA703A144, 0xA703E000, 0xA707A144, 0xA307A958,
    // a pass over a whole picture that does go into an MSAA target (a race with msaa and Rygar Edition)
    0x408F9158,
    // A ground draw at Tsukuba and the specialized samplers and alpha tests seen in menus and races.
    // Keep only observed combinations so boot doesn't compile every sampler for every blend state.
    0x03042168,
    0x00089364, 0x000A1364, 0x00191364, 0x001B9000, 0x001B9344, 0x001B9348, 0x001BA144, 0x001BA148, 0x001BA344, 0x001BE144,
    0x001C2000, 0x001F9000, 0x001FA144, 0x001FA148, 0x001FA158, 0x001FE000, 0x001FE144, 0x002FE000, 0x003BA144, 0x003BA148,
    0x003BE144, 0x003C2000, 0x003F9000, 0x003FA144, 0x003FA158, 0x003FE000, 0x003FE144, 0x031FA144, 0x031FA168, 0x031FE000,
    0x031FE144, 0x032FA144, 0x032FE000, 0x032FE144, 0x033FA144, 0x033FA168, 0x033FE000, 0x033FE144, 0x0B1BA144, 0x0B1BA148,
    0x0B1BE144, 0x0B1C1144, 0x0B1C2000, 0x0B1C2168, 0x0B1FA158, 0x0B1FE000, 0x0B1FE144, 0x0B2FE000, 0x0B3BA144, 0x0B3BA148,
    0x0B3BA344, 0x0B3BE144, 0x0B3C2000, 0x0B3FA158, 0x0B3FE000, 0x0B3FE144,
};
