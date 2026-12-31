#pragma once
// Real shadows of what stands on a course (src/hal/rygar/casters.h), for the night and weather pass (envlight.cpp): the course seen
// from the sun, three times around the camera, each wider and coarser than the one before, once as far as one sees, and once from
// straight above, for how much of the sky a place sees. GT4's sun never moves and its shadows are painted (they are taken away: gt4_rygar_course_paint).
#include <cstdint>

#include <d3d12.h>

namespace hal::rygar
{
struct CourseGround;
}
namespace castshadow
{
constexpr int kNear = 3, kSky = 3, kWide = 4, kMaps = 5; // the three around the camera, the one from above, the one of the whole course
struct Map
{
    float rows[3][4]{}; // a place in the world to the map: x and y 0..1, z the depth in it
};
struct Maps
{
    Map map[kMaps];
    float texel[kMaps]{};  // metres along u (across)
    float texelV[kMaps]{}; // metres along v (up/along)
    bool any = false;
};
bool Make(ID3D12Device* device); // its shaders
// Brings the maps up to date for a camera at centre (with optional horizontal look direction forward to push cascades ahead of the
// camera; reuse: keep existing maps when still in range, e.g. for the rear-view mirror). sun: towards it; 0 strength leaves the
// sun's maps as they are. Sets its own heap, root and pipeline; the maps are readable by pixel shaders before and after
bool Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, const hal::rygar::CourseGround& ground, const float centre[3], const float forward[3], bool reuse, const float sun[3], bool sunny, int quality, Maps& out);
ID3D12Resource* Texture(); // the maps: an array of kMaps, R32_FLOAT as seen by a shader; null before the first
// 32x32x5 R32G32_FLOAT (minDepth, maxDepth) per 64x64 (or 32x32 at 1024) shadow texel block, for exact early-out in CastOne/SkySeen
ID3D12Resource* Bounds();
}
