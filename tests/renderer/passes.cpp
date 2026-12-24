#include "hal/gs.h"
#include "host/settings.h"
#include <cassert>
#include <map>
#include <utility>

// Exercise the production pass optimizer without a device.
namespace hal
{
double GameSeconds() { return 0; }
void TilesLearned(uint64_t) {}
bool InBetweens() { return false; }
}
struct { uint64_t number = 1; } g_r;
Settings& GetSettings() { static Settings s; return s; }
void Log(const char*, ...) {}
bool SameGrids(uint32_t, uint32_t) { return true; }
int MultiviewCount() { return 1; }
using OwnPic = hal::GsFrame::OwnPic;
constexpr int kDeadPrim = hal::GsPrim::kDeadPrim, kCurvePass = hal::GsPrim::kCurvePass;
#include "host/renderer/passes.inl"

int main()
{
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

    // Two cars, each with its reflection drawn into the one 256 x 256 buffer (FBP 10) from the surroundings (FBP 1): the
    // first gets a picture of its own, both come before the scene, and the last stays in GT4's buffer.
    hal::GsPrim around{};
    around.type = 6, around.count = 2, around.frame = (10u << 16) | 1;
    hal::GsPrim pic{};
    pic.type = 6, pic.count = 2, pic.prim = 1 << 4, pic.fbTex = 32, pic.frame = (4u << 16) | 10, pic.scissor = 0x00FF000000FF0000ull;
    pic.v[1].x = pic.v[1].y = 256.0f;
    hal::GsPrim car{};
    car.type = 3, car.count = 3, car.prim = 1 << 4, car.fbTex = 320, car.frame = 10u << 16, car.scissor = (447ull << 48) | (639ull << 16);
    car.v[0].x = 100, car.v[1].x = 700, car.v[2].x = 200, car.v[0].y = 50, car.v[1].y = 60, car.v[2].y = 90;
    hal::GsFrame cars;
    cars.prims = {around, pic, car, pic, car};
    OwnReflections(cars);
    assert(cars.own.size() == 2 && cars.prims.size() == 5);
    assert(cars.prims[0].Destination() == 32 && cars.prims[1].Destination() == 320 && cars.prims[2].Destination() == 320);
    assert(((cars.prims[1].frame >> 9) & 0x7F) == 1 && ((cars.prims[2].frame >> 9) & 0x7F) == 0);
    assert(cars.prims[3].fbTex == (320 | 1 << 16) && cars.prims[4].fbTex == 320);
    assert(cars.own[1].into == 0 && cars.own[1].box[0] == 100 && cars.own[1].box[1] == 50 && cars.own[1].box[2] == 640 && cars.own[1].box[3] == 90);
    const auto once = cars.prims.size();
    OwnReflections(cars); // (a prepared picture merged with another: not again)
    assert(cars.own.size() == 2 && cars.prims.size() == once);
    // (one car alone: GT4's own buffer, as ever)
    hal::GsFrame one;
    one.prims = {around, pic, car};
    OwnReflections(one);
    assert(one.prims[1].Destination() == 320 && one.prims[2].fbTex == 320);
}
