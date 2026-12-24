#include "hal/gs.h"
#include "host/settings.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Exercise the production pass optimizer without a device.
namespace hal
{
double GameSeconds() { return 0; }
void TilesLearned(uint64_t) {}
}
struct { uint64_t number = 1; } g_r;
Settings& GetSettings() { static Settings s; return s; }
void Log(const char*, ...) {}
bool SameGrids(uint32_t, uint32_t) { return true; }
float g_grid[2]{ 3, 2 };
bool GridAt(uint32_t, float (&by)[2]) { return by[0] = g_grid[0], by[1] = g_grid[1], true; }
struct LampCheck { size_t at = 0; uint32_t out = 0; std::vector<std::array<float, 4>> of; } g_lampCheck;
constexpr int kDeadPrim = hal::GsPrim::kDeadPrim, kCurvePass = hal::GsPrim::kCurvePass;
#include "host/renderer/passes.inl"

// GT4's test of lamp k, its patch of the scene (FBP 6720) at x: worked out in FBP 16288, its result pixel k of 16256
void AddLamp(std::vector<hal::GsPrim>& v, int k, float x)
{
    const auto sprite = [&](uint32_t fbp, uint32_t mask, uint32_t prim, float x0, float y0, float size) {
        hal::GsPrim p{};
        p.type = 6, p.count = 2, p.prim = prim, p.frame = uint64_t(mask) << 32 | 10 << 16 | fbp / 32, p.zbuf = 1ull << 32, p.test = 0x3820C, p.scissor = 1023ull << 16 | 1023ull << 48, p.fbTex = -1;
        p.v[0].x = x0 - .5f, p.v[0].y = y0 - .5f, p.v[1].x = x0 + size - .5f, p.v[1].y = y0 + size - .5f;
        return p;
    };
    const auto reads = [](hal::GsPrim p, int fbp, float u, float size) {
        p.fbTex = fbp, p.tex0 = 6ull << 26 | 6ull << 30 | uint64_t(fbp), p.clamp = 5, p.v[0].s = p.v[0].t = u, p.v[1].s = p.v[1].t = u + size;
        return p;
    };
    if (v.empty())
        v.push_back(sprite(16288, 0, 0xE, 0, 0, 1));
    v.push_back(sprite(6720, 0xFFFFFF, 0xE, x, 100, 12));
    v.push_back(sprite(6720, 0xFFFFFF, 0xE, x, 100, 10));
    v.back().test = 0x5820C;
    v.push_back(reads(sprite(16288, 0xFFFFFF, 0x11E, 0, 0, 11), 6720, x, 11));
    for (const auto [to, from] : { std::pair{ 5.f, 10.f }, { 4.f, 5.f }, { 2.f, 4.f }, { 1.f, 2.f } })
        v.push_back(reads(sprite(16288, 0xFFFFFF, 0x11E, 0, 0, to), 16288, 0, from));
    v.push_back(reads(sprite(16256, 0, 0x15E, float(k), 0, 1), 16288, 0, 0));
    v.back().alpha = 0x88;
}
void LampTests()
{
    const auto lamps = [](std::initializer_list<float> at) {
        hal::GsFrame f;
        int k = 0;
        for (const float x : at)
            AddLamp(f.prims, k++, x);
        return f;
    };
    const auto live = [](const hal::GsFrame& f) { return size_t(std::count_if(f.prims.begin(), f.prims.end(), [](const auto& p) { return p.type != kDeadPrim; })); };
    const auto changes = [](const hal::GsFrame& f) { // (how often another target is drawn to)
        int n = 0;
        uint32_t last = ~0u;
        for (const auto& p : f.prims)
            if (p.type != kDeadPrim)
                n += p.Destination() != last, last = p.Destination();
        return n;
    };
    // five apart from one another: four together in one round, the fifth as it was
    hal::GsFrame f = lamps({ 100, 200, 300, 400, 500 });
    const auto was = f.prims;
    assert(changes(f) == 1 + 5 * 3);
    FoldLampTests(f);
    assert(f.prims.size() == was.size() && live(f) == 1 + 4 * 7 - 1 + 8 && changes(f) == 5 + 3);
    for (size_t k = 0; k < 8; k++)
        assert(f.prims[33 + k].Destination() == was[33 + k].Destination() && f.prims[33 + k].fbTex == was[33 + k].fbTex && f.prims[33 + k].v[0].x == was[33 + k].v[0].x);
    // the second and the third touch: the third's clearing comes after the second's patch is taken
    f = lamps({ 100, 200, 208, 400, 500 });
    FoldLampTests(f);
    const auto clears = [](const hal::GsPrim& p) { return p.type == 6 && p.v[0].x == 207.5f && p.test == 0x3820C && p.Destination() == 6720; };
    const auto takes = [](const hal::GsPrim& p) { return p.type == 6 && p.fbTex == 6720 && p.v[0].s == 200; };
    const auto cleared = std::find_if(f.prims.begin(), f.prims.end(), clears), took = std::find_if(f.prims.begin(), f.prims.end(), takes);
    assert(took != f.prims.end() && cleared != f.prims.end() && took < cleared);
    // columns on whole samples
    g_grid[0] = 2.0625f + 1 / 32.f;
    f = lamps({ 100, 200, 300 });
    FoldLampTests(f);
    assert(std::any_of(f.prims.begin(), f.prims.end(), [](const auto& p) { return p.type == 6 && p.fbTex == int(kLampPage) && p.v[0].s >= 32; }));
    g_grid[0] = 3;
    // left alone: two lamps, one that writes depths, one result over another
    const auto same = [&](hal::GsFrame g) {
        const size_t n = live(g);
        FoldLampTests(g);
        return live(g) == n && std::none_of(g.prims.begin(), g.prims.end(), [](const auto& p) { return p.Destination() == kLampPage; });
    };
    assert(same(lamps({ 100, 200 })));
    f = lamps({ 100, 200, 300 });
    f.prims[9].zbuf = 0;
    assert(same(f));
    f = lamps({ 100, 200, 300 });
    f.prims[16].v[0].x -= 1, f.prims[16].v[1].x -= 1;
    assert(same(f));
}

int main()
{
    LampTests();
    GetSettings().profile = Profile::Enhanced;
    GetSettings().deflicker = false;
    hal::GsPrim z{};
    z.type = 6;
    z.prim = 1 << 4;
    z.frame = (0x30 << 24) | 2;
    z.tex0 = 0x30 << 20;
    z.zbuf = 1ull << 32;
    hal::GsPrim copy{};
    copy.type = hal::GsPrim::kLocalCopy;
    copy.tex0 = 64;
    copy.frame = 3;
    hal::GsFrame f;
    f.prims = {z, copy};
    DropDead(f);
    assert(f.prims[0].type == 6);
    f.prims[1].tex0 = 32;
    DropDead(f);
    assert(f.prims[0].type == kDeadPrim);
    z.memClutFbp = 64;
    assert(z.ReadsTarget(64, false));
    z.memClutFbp = -1;
    z.fbTex = 64;
    assert(z.ReadsTarget(64) && !z.ReadsTarget(64, false));

    hal::GsPrim glare{};
    glare.type = 6;
    glare.prim = 0x50;
    glare.fbTex = 96;
    glare.alpha = 0x58;
    glare.zbuf = 1ull << 32;
    glare.v[0].x = glare.v[0].y = -0.5f;
    glare.v[1].x = 639.5f;
    glare.v[1].y = 447.5f;
    auto dark = glare;
    dark.prim = 0x40;
    dark.fbTex = -1;
    dark.alpha = (127ull << 32) | 0xA9;
    dark.v[1].rgba = 0x80000000;
    auto display = glare;
    display.frame = (1 << 24) | 1;
    display.prim = 0x110;
    display.fbTex = 0;
    display.memPal = 1;
    display.v[1].y = 223.5f;
    display.v[1].s = 640;
    display.v[1].t = 448;
    f.prims = {glare, dark, copy, display};
    FoldDarken(f);
    assert(f.prims.size() == 4 && f.prims[1].type == kDeadPrim && f.prims[0].composite.fix == 127);
    FoldScene(f);
    assert(f.prims[0].type == 6); // source overwritten before display
    f.prims[2].frame = 4;
    FoldScene(f);
    assert(f.prims[0].type == kDeadPrim && f.prims[3].composite.scene == 0);
    assert(f.prims[3].ReadsTarget(0) && f.prims[3].ReadsTarget(96));

    // O(N) backward DropDead: chained dead Z-copies cascade out, while any later
    // Z-test, fbTex, memIdxFbp, or blended color write keeps its Z-copy alive.
    {
        hal::GsPrim z1 = z; // scene(fbp 0) -> half(fbp 64)
        z1.frame = (0x30 << 24) | 2;
        z1.fbTex = 0;
        hal::GsPrim z2 = z; // half(fbp 64) -> quarter(fbp 96)
        z2.frame = (0x30 << 24) | 3;
        z2.fbTex = 64;
        f.prims = { z1, z2 };
        DropDead(f);
        assert(f.prims[0].type == kDeadPrim && f.prims[1].type == kDeadPrim);

        // Quarter read by a later Z-tested sprite keeps BOTH z2 and z1 alive.
        hal::GsPrim spray{};
        spray.type = 6;
        spray.test = (1ull << 16) | (2ull << 17); // ZTE=1, ZTST=GEQUAL
        spray.zbuf = (1ull << 32) | 3;            // ZBP=96
        f.prims = { z1, z2, spray };
        DropDead(f);
        assert(f.prims[0].type == 6 && f.prims[1].type == 6);

        // Blended non-Z draw targeting fbp 96 keeps z2 (and therefore z1) alive.
        hal::GsPrim blend{};
        blend.type = 6;
        blend.prim = 1 << 6;
        blend.frame = 3; // fbp 96, PSMCT32
        f.prims = { z1, z2, blend };
        DropDead(f);
        assert(f.prims[0].type == 6 && f.prims[1].type == 6);

        // Dead primitive between z2 and end must not keep z2 alive.
        hal::GsPrim dead{};
        dead.type = kDeadPrim;
        dead.fbTex = 96;
        f.prims = { z1, z2, dead };
        DropDead(f);
        assert(f.prims[0].type == kDeadPrim && f.prims[1].type == kDeadPrim);
    }
}
