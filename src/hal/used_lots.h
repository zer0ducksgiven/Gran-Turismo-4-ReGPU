#pragma once
// Z-tune's random used car lots (used_lots.cpp)
#include <cstdint>
#include <string>

namespace hal
{
uint32_t UsedLotsSalt(); // the memory card's own number, 0 with the lots as GT4 has them
uint32_t UsedLotsHash(uint32_t a, uint32_t b, uint32_t c);
void UsedLotsRare(const std::string& label, bool rare); // the list's tag for a car
}
