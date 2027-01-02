// Scratches along the cars from scraping walls and each other (Z-tune's car damage; native renderer only).
//
// The game says where a car slid against something (src/game/runtime/damage.c, gt4_damage_slide). How worn each part of
// its four faces is so far is kept here: a small map a face, laid over the car body's box as a livery is (livery.h).
// The pixel shader draws the scratches from it (gs.hlsl, Scratches): fine lines along the car, more and deeper ones the
// more worn it is there, with a little of the other car's paint.
#pragma once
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

bool Any();        // some car has scratches
bool Has(int car);
uint32_t Race();   // changes when a race starts and all are gone
// The cars' colours, as the renderer finds them
void SetPaint(int car, const float rgb[3]);
// For the renderer: a car's map when it is not version `seen` (which it brings up to date)
bool Take(int car, uint32_t& seen, uint8_t* out);
// Which cells of a car's map are worn at all: a bit a column, for each row of each face
struct WornCells { uint64_t row[kFaces][kRows]; };
bool Cells(int car, WornCells& out);
// Whether a part of the body can show any: its box from the body's middle and half the body's size, as the shader has them (metres)
bool Reaches(const WornCells& cells, const float lo[3], const float hi[3], const float half[3]);
bool TakeHead(uint32_t& seen, uint8_t* out);
} // namespace scratches
