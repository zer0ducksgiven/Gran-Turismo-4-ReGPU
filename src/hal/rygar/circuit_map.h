#pragma once
// The pictures of the Circuit Experience's pages, made from the disc's own files when the game asks for them: a trial's map,
// drawn from its course, and a circuit's photo, from the Circuits pages.
#include <cstdint>
#include <span>
#include <vector>

#include "hal/mod_mesh.h"

namespace hal::rygar
{
struct MapPoint
{
    float x, y, at; // the middle of the road, and how far round the lap it is (m)
};
// The middle of a course's road, from its file (crs/<name>); empty: not a course file as expected
std::vector<MapPoint> CourseLine(std::span<const uint8_t> file, float& length);
// The course with the part from start to goal lit; an arrow where it starts, a chequered flag where it ends
mods::Image DrawTrial(const std::vector<MapPoint>& line, float length, float start, float goal, uint32_t w, uint32_t h);
// One of the game's 256-colour pictures (a Tex1 with one); empty: another kind
mods::Image ReadPicture(std::span<const uint8_t> file);
mods::Image Crop(const mods::Image& from, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
}
