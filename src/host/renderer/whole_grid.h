#pragma once
// How long a render target keeps the grid that GS addressing needs (Target::wholeAt in gs_renderer.cpp).
//
// GT4 reads some targets back by their place in the GS's memory: a camera's cut keeps the old picture in the buffers' alpha
// bytes and fades from it. Such a target has whole samples a GS pixel, two lines to each column, until nothing has read it so
// for a while: each change of the grid makes a texture and draws the old one into it, so one that is read now and then
// must not change to and fro.
//
// In the menus that while is 600 pictures. A race draws its 3D scene into the target: at 3440 x 1440 that was 3440 x 3584, two and a half
// times the pixels its lines are made for, 4 samples each. A start whose cut reads the scene cost that for 600 pictures: 15 s at 24 ms each
// in the snow, where the rest of the race took 6. There 60 do: a fade reads the target in each of its pictures.
#include <cstdint>

namespace whole_grid
{
constexpr uint64_t kMenus = 600, kRace = 60; // pictures
constexpr bool Lasts(uint64_t now, uint64_t wholeAt, bool race, uint64_t more = 0) { return wholeAt && now - wholeAt < (race ? kRace : kMenus) + more; }
}
