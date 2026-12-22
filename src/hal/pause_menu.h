#pragma once

#include <cstdint>
#include <vector>

namespace hal
{
// The race pause menu's movie (menu/common/pause.strb, the disc's or a mod's) with a Camera Settings button and page
// for the Ultracam; empty when it is not the movie expected. Made once at start-up, with the disc's other files.
std::vector<uint8_t> PauseCameraMenu(std::vector<uint8_t> movie);
// Whether the game has it (the pause menu's own page replaces the overlay page then).
bool PauseCameraMenuReady();
}
