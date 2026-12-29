#pragma once
#include <cstdint>

namespace hal
{
// Before GT4's sound registers are written (iop_sound.cpp): which voices are the player's engine now. notes: the voices, a bit
// each of core 0 and 1, that start a note with this write.
void EngineVoicesStep(const uint32_t notes[2]);
// How much of the road about a place on the course is under a roof, 0 to 1 (engine_roofs.cpp); ax, az: the way along it
float Roofed(float x, float y, float z, float ax, float az);
}
