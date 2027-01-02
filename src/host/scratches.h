// Scratches along the cars from scraping walls and each other (Z-tune's car damage; native renderer only).
//
// The game says where a car slid against something (src/game/runtime/damage.c, gt4_damage_slide). How worn each part of
// its four faces is so far is kept here: a small map a face, laid over the car body's box as a livery is (livery.h).
// The pixel shader draws the scratches from it (gs.hlsl, Scratches): fine lines along the car, more and deeper ones the
// more worn it is there, with a little of the other car's paint.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace scratches
{
constexpr int kCars = 32;
constexpr uint32_t kCols = 64, kRows = 16, kFaces = 4; // (faces: left, right, back, front; columns along it, back to front or left to right)
constexpr float kRowMetres = 0.08f;                    // a row's height, the first at the body's lowest point
constexpr uint32_t kCarBytes = kCols * kRows * kFaces * 4; // (a cell: how worn, 0..255; what did it, 0 a wall, 1 + a car)
constexpr uint32_t kHeadBytes = kCars * 16;            // the cars' paint colours before them
constexpr uint32_t kBytes = kHeadBytes + kCars * kCarBytes;

// Occupied texels of the map actually uploaded for this car. A panel outside
// all four rectangles can use the regular batched body draw.
struct ScratchBounds
{
    struct Rect { uint32_t left = kCols, right = 0, bottom = kRows, top = 0; };
    Rect faces[kFaces];

    void Add(uint32_t face, uint32_t col, uint32_t row)
    {
        Rect& r = faces[face];
        r.left = std::min(r.left, col), r.right = std::max(r.right, col);
        r.bottom = std::min(r.bottom, row), r.top = std::max(r.top, row);
    }

    bool Touches(const float* panel, const float* box) const
    {
        // Same coordinates as Scratches in gs.hlsl. X is unchanged after
        // both flips, Z is reversed. Height starts at the body's bottom.
        const float metre = box[7];
        const float lo[] = { (panel[0] - box[0]) * metre, (panel[1] - box[1] + box[5]) * metre, (box[2] - panel[5]) * metre };
        const float hi[] = { (panel[3] - box[0]) * metre, (panel[4] - box[1] + box[5]) * metre, (box[2] - panel[2]) * metre };
        for (uint32_t face = 0; face < kFaces; face++)
        {
            const Rect& r = faces[face];
            if (r.left == kCols)
                continue;
            const int axis = face < 2 ? 0 : 2, along = 2 - axis;
            if (face & 1 ? hi[axis] < -0.001f : lo[axis] > 0.001f)
                continue;
            // Bilinear filtering reaches one texel from its centre. Outside
            // the map the shader clamps to the border, so leave that end open.
            if ((r.bottom && hi[1] < (float(r.bottom) - 0.5f) * kRowMetres - 0.001f) ||
                (r.top + 1 < kRows && lo[1] > (float(r.top) + 1.5f) * kRowMetres + 0.001f))
                continue;
            const float half = box[4 + along] * metre;
            const float pad = face < 2 ? 0.301f : 0.181f; // ragged, or ragged * 0.6
            if ((r.left && hi[along] < ((float(r.left) - 0.5f) * 2 / kCols - 1) * half - pad) ||
                (r.right + 1 < kCols && lo[along] > ((float(r.right) + 1.5f) * 2 / kCols - 1) * half + pad))
                continue;
            return true;
        }
        return false;
    }
};

bool Any();        // some car has scratches
bool Has(int car);
uint32_t Race();   // changes when a race starts and all are gone
// The cars' colours, as the renderer finds them
void SetPaint(int car, const float rgb[3]);
// For the renderer: a car's map when it is not version `seen` (which it brings up to date)
bool Take(int car, uint32_t& seen, uint8_t* out);
bool TakeHead(uint32_t& seen, uint8_t* out);
} // namespace scratches
