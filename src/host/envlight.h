#pragma once
// Rygar Edition's night and weather in the race's picture (src/host/envlight.cpp; docs/RYGAR-EDITION-PLAN.md, 5.8). GT4 paints
// its courses for one hour of one kind of day: once the world is drawn (before the lamps' flares and the HUD) this pass reads it
// with its Z buffer and lights it again for the hour and the sky: the night and the moon, the cars' headlights, the lights
// beside the track, fog, wet and snowy road, rain and snow in the air.
//
// The picture carries its own number (a mark in the display list: src/game/runtime/rygar_scene.c), so the lamps are where that
// very picture has them, however far the renderer is behind.
#include <cstdint>

#include <d3d12.h>

namespace envlight
{
// Marks in a frame's primitives (hal::GsPrim::Mark): the scene begins, the world is drawn (but for the mirror), the mirror's is
enum : uint32_t { kScene = 1, kWorldDrawn = 2, kMirrorDrawn = 3 };

struct Target
{
    ID3D12Resource *scene, *depth;  // the world as drawn (a copy, readable), its Z buffer (R32_TYPELESS, in DEPTH_WRITE; left there)
    D3D12_CPU_DESCRIPTOR_HANDLE rtv; // what is drawn into (in RENDER_TARGET)
    int view = -1;                  // the screen or eye (SsLightCamera)
    float depthK = 0.1f, depthBase = 0; // depth = depthK / w + depthBase
    UINT gsW = 640, gsH = 448;      // the world's picture in GS pixels
    float sx = 1, sy = 1;           // target pixels a GS pixel
    UINT slot = 0;                  // the renderer's frame slot (its memory is used again once that comes round)
    uint64_t frame = 0;             // and the frame's number
};
bool On(); // there may be something to do: the feature is on
bool Has(uint32_t picture); // this picture has weather to draw
// Draws it. Sets its own descriptor heap, root signature and pipeline: the caller sets its own again. False: nothing was drawn
bool Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, const Target& t);
}
