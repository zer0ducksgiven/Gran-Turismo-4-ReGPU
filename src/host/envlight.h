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
struct Target
{
    ID3D12Resource *scene, *depth;  // the world as drawn (a copy, readable), its Z buffer (R32_TYPELESS, in DEPTH_WRITE; left there)
    D3D12_CPU_DESCRIPTOR_HANDLE rtv; // what is drawn into (in RENDER_TARGET)
    int view = -1;                  // the screen or eye
    UINT gsW = 640, gsH = 448;      // the world's picture in GS pixels
    float sx = 1, sy = 1;           // target pixels a GS pixel
    UINT slot = 0;                  // the renderer's frame slot (its memory is used again once that comes round)
    uint64_t frame = 0;             // and the frame's number
    ID3D12Resource* normals = nullptr; // which way the cars' surfaces face in the view, where alpha is 1 (R10G10B10A2, readable; car_normals.inl). Null: by the depths
    const uint32_t* carTiles = nullptr; // optional 32x18 bitmask (18 uint32_t rows) of tiles touched by normals over [0, gsW*sx) x [0, gsH*sy)
};
bool On(); // there may be something to do: the feature is on
bool Due(); // or it is a challenge run, some of whose races have weather: its shaders are wanted by then
void Warm(ID3D12Device* device); // its shaders are made: with the first pictures, or the first race's menu began in daylight
bool Has(uint32_t picture); // this picture has weather to draw
float Normals(uint32_t picture); // up to how many metres away its cars are lit by something that Target::normals counts for. 0: nothing does
// Draws it. Sets its own descriptor heap, root signature and pipeline: the caller sets its own again. False: nothing was drawn
void Note(uint32_t picture, bool drawn); // whether a world that is drawn got it: one that didn't flickers, the log says so
struct Count { uint32_t lit = 0, unlit = 0, cars = 0; }; // worlds so far, and the cars whose lamps the last one had
Count Counted();
// Before Draw, once the course is drawn and nothing that stands on it: where the road is wet or white (t.scene and t.rtv aren't used).
// A picture that didn't have it finds its road from the finished world
bool HasGround(uint32_t picture);
float Dials(uint32_t picture); // how brightly the instruments of a car are lit in it: with the cars' lamps, most by night. 0: the lamps are off
bool Aside(uint32_t picture); // the world behind for the cockpit's mirrors (hal/mirrors.h), which is not in the scene
void DrawGround(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, const Target& t);
// Before those, once the sky is drawn and nothing of the course: a copy of it from the target (in COPY_SOURCE)
void KeepSky(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, ID3D12Resource* target, const Target& t);
bool Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, const Target& t);
}
