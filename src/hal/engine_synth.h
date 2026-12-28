#pragma once
#include <cstdint>

namespace hal
{
// Before GT4's sound registers are written (iop_sound.cpp): which voices are the player's engine now. notes: the voices, a bit
// each of core 0 and 1, that start a note with this write.
void EngineVoicesStep(const uint32_t notes[2]);
}
