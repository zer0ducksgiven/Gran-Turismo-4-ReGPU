// The pipelines made at boot (renderer/pso_keys.h) are those the game draws with: a first start, with no cache file, makes
// none while something is drawn. The keys below were made during races of version 0.10.4's renderer as the list had none
// of the shapes drawn many at a time, nor of the shaders that share a pipeline.
#include "host/renderer/pso_keys.h"
#include <cstdio>
#include <iterator>

namespace
{
int bad = 0;
void Check(bool ok, const char* what, uint32_t key)
{
    if (!ok)
        bad++, std::printf("%08X: %s\n", key, what);
}

constexpr uint32_t kPlainRaces[] = { // Route 5 and New York dry, Tsukuba wet, Seattle
    0x83039348, 0x8303A144, 0x8303A148, 0x8303A348, 0x8303E144, 0x83042000, 0x8307A144, 0x8307A158, 0x8307A168, 0x8307A958,
    0x8307E000, 0x8307E144, 0x830B9348, 0x830BA144, 0x830BA148, 0x830BA348, 0x830BE144, 0x830C2000, 0x830FA144, 0x830FA158,
    0x830FA168, 0x830FE000, 0x830FE144, 0x834FA158, 0x834FE144, 0x83CC2000, 0x83CFA958, 0x8B006000, 0x0B006000,
    0x830FA164, 0x004F9158, // (a replay; clarity off)
};
constexpr uint32_t kCockpitRaces[] = { // from the driver's seat: Tsukuba, Deep Forest and Route 5
    0x000FD000, 0x8107A000, 0x8107A144, 0x8107A148, 0x8107A158, 0x8107E000, 0x8107E144, 0x810FA000, 0x810FA144, 0x810FE000, 0x810FE144,
    0x814FA158, 0x814FE000, 0x8503E000, 0x8507E000, 0x850BE000, 0x850FE000, 0x89006000, 0x8D006000, 0xA303A144, 0xA303E144,
    0xA3042000, 0xA307A144, 0xA307A158, 0xA307E000, 0xA307E144, 0xA30BA144, 0xA30BE144, 0xA30C2000, 0xA30FA144, 0xA30FA158,
    0xA30FE000, 0xA30FE144, 0xA707E000, 0xA70FE000, 0xAF006000,
};
constexpr uint32_t kSharpMsaaRaces[] = { // Seattle with msaa and sharp_textures, and Route 5 with Rygar Edition
    0x931B9348, 0x931BA144, 0x931BA148, 0x931BE144, 0x931C2000, 0x931FA144, 0x931FE000, 0x931FE144, 0xC303A144, 0xC303A148,
    0xC303E144, 0xC3042000, 0xC3079148, 0xC307A144, 0xC307A158, 0xC307A958, 0xC307E000, 0xC307E144, 0xC30BA144, 0xC30BE144,
    0xC30F9148, 0xC30FE000, 0xC34FA158, 0xC34FE144, 0xC3CC2000, 0xC3CFA958, 0xCB006000, 0xD31BA144, 0xD31BA148, 0xD31BE144,
    0xD31C2000, 0xD31FA144, 0xD31FA158, 0xD31FE000, 0xD31FE144, 0x408F9158,
};
}

int main()
{
    const std::vector<uint32_t> known(std::begin(kKnownPsos), std::end(kKnownPsos));
    PsoWays ways;
    const std::set<uint32_t> plain = PsoKeysFor(known, ways);
    for (const uint32_t k : kPlainRaces)
        Check(plain.count(k), "drawn, not made at boot", k);
    for (const uint32_t k : kCockpitRaces)
        Check(plain.count(k), "drawn from the cockpit, not made at boot", k);
    ways.sharp = ways.msaa = true;
    const std::set<uint32_t> all = PsoKeysFor(known, ways);
    for (const uint32_t k : kPlainRaces)
        Check(all.count(k), "drawn in a race, not made at boot with msaa and sharp_textures", k);
    for (const uint32_t k : kSharpMsaaRaces)
        Check(all.count(k), "drawn in a race with msaa and sharp_textures, not made at boot", k);

    // None is made that no draw can take: a shader that is not there, a kind another one stands for, settings that are off
    for (const auto* made : { &plain, &all })
        for (const uint32_t k : *made)
        {
            Check(!PlainOf(k) || !PlainEntry(PlainOf(k)).empty(), "there is no such shader", k);
            Check(PsoDrawn(k, ways.merge) == k, "its draws take another pipeline", k);
            Check(!(k & kInstancedBit) || k & kNativeBit, "instanced, and no shape", k);
        }
    for (const uint32_t k : plain)
        Check(!(k & (kSharpBit | kMsaaBit)), "made for a setting that is off", k);

    // A cache file's keys, from any version and any settings, come to the same pipelines, and again to themselves
    ways = {};
    std::vector<uint32_t> kept(all.begin(), all.end());
    Check(PsoKeysFor(kept, ways) == plain, "a cache kept with other settings makes other pipelines", 0);

    // The same known states still cover every draw with either level of shader sharing.
    for (const int merge : { 1, 2 })
    {
        PsoWays shared;
        shared.merge = merge;
        const auto merged = PsoKeysFor(known, shared);
        for (const uint32_t k : plain)
            Check(merged.count(PsoDrawn(k, merge)), "missing with shared pixel shaders", k);
        const std::vector<uint32_t> restart(merged.begin(), merged.end());
        Check(PsoKeysFor(restart, shared) == merged, "shared cache changes on restart", merge);
        for (const uint32_t k : merged)
            Check(PsoDrawn(k, merge) == k, "shared pipeline cannot be drawn", k);
    }
    for (const uint32_t k : { 0x83042168u, 0x831FA144u, 0x832FE000u, 0x8B3BA144u, 0x8B1C2168u, 0x003BA148u })
        Check(plain.count(k), "missing specialized sampler or alpha test", k);

    // The switches that draw the old way get the old pipelines
    ways.instanced = false, ways.merge = 0;
    for (const uint32_t k : PsoKeysFor(known, ways))
        Check(!(k & kInstancedBit) || OwnShaders(k), "instanced with GT4_SHAPE_INDIRECT=0", k);
    for (const uint32_t k : { 0x0B0B9348u, 0x030FE144u, 0x0303E144u })
        Check(PsoKeysFor(known, ways).count(k), "missing with GT4_SHAPE_INDIRECT=0 and GT4_PS_MERGE=0", k);

    // quick_shading: every draw of a race's shapes finds its quick pipeline made, and none is made that has no shader
    ways = {}, ways.quick = true;
    const std::set<uint32_t> quick = PsoKeysFor(known, ways);
    size_t shapes = 0;
    for (const uint32_t k : quick)
    {
        Check(!PlainOf(k) || !PlainEntry(PlainOf(k), true).empty(), "there is no such shader with quick_shading", k);
        Check(PsoDrawn(k, ways.merge, true) == k, "its draws take another pipeline with quick_shading", k);
        Check(!(k & kInstancedBit) || k & kNativeBit, "instanced, and no shape, with quick_shading", k);
        shapes += k & kQuickBit && k & kNativeBit;
    }
    for (const uint32_t own : { kOwnBits, kOwnBits | kSunBits }) // (a livery's shape, an interior's)
        Check(OwnPlainEntry(PsoDrawn(own | kNativeBit | kQuickBit | 1u << kPlainShift | 15u << 15, 2, true)).find("SHARP") == std::string::npos, "sharp without sharp_textures", own);
    Check(shapes > 50, "few quick pipelines for the shapes", uint32_t(shapes));
    for (const uint32_t k : plain)
        Check(quick.count(k), "missing with quick_shading, which draws some things the exact way", k);
    return bad ? 1 : 0;
}
