#pragma once
#include <cstdint>
#include <vector>

namespace hal
{
inline constexpr char kOptionPack[] = "projects/option/US/OptionRoot.gpb"; // the option screen's pictures
// The pack with the ReGPU tiles' own pictures in it; empty: it is not as expected
std::vector<uint8_t> OptionIcons(const std::vector<uint8_t>& pack);
}
