#pragma once
#include <cstring>

namespace renderer
{
// Only rows 4, 5 and 23..25 are computed for this draw. Write each
// byte once in ascending order, without reading mapped upload memory.
inline void WriteShapeRows(float* out, const float (&source)[23][4], const float (&draw)[26][4])
{
    constexpr auto row = sizeof source[0];
    std::memcpy(out, source, 4 * row);
    std::memcpy(out + 4 * 4, draw + 4, 2 * row);
    std::memcpy(out + 6 * 4, source + 6, 17 * row);
    std::memcpy(out + 23 * 4, draw + 23, 3 * row);
}
}
