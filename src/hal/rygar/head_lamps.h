#pragma once
// Which of a car's front lamps its two beams come from. GT4 has a list of them with no word on what each is: side lamps, fog lamps and
// a rally car's extra ones are in it too, often further out than the headlights (the NSX, the MR2 and others with pop-up ones).
#include <algorithm>
#include <cmath>
#include <vector>

namespace hal::rygar
{
struct FrontLamp
{
    float x, y, z;       // in the car: x to its side, y up, z behind it
    float size;          // width by height; the headlights have the greatest
    float r, g, b;
};
// The left one and the right one, or the only one: the highest of the great lamps at the nose, there the outermost, with what stands right beside it
inline std::vector<FrontLamp> HeadLamps(const std::vector<FrontLamp>& all)
{
    float great = 0, nose = 0, top = -1e9f;
    for (const FrontLamp& l : all)
        nose = std::min(nose, l.z);
    const auto front = [&](const FrontLamp& l) { return l.z < nose + .6f; }; // (the 240RS has one at each mirror)
    for (const FrontLamp& l : all)
        if (front(l))
            great = std::max(great, l.size);
    const auto main = [&](const FrontLamp& l) { return front(l) && l.size >= great * .7f; };
    for (const FrontLamp& l : all)
        if (main(l))
            top = std::max(top, l.y);
    std::vector<FrontLamp> two;
    for (const float side : { -1.0f, 1.0f })
    {
        float out = -1;
        for (const FrontLamp& l : all)
            if (main(l) && l.y > top - .1f && l.x * side >= 0)
                out = std::max(out, l.x * side);
        FrontLamp sum{};
        int n = 0;
        for (const FrontLamp& l : all)
            if (main(l) && l.y > top - .1f && l.x * side >= 0 && l.x * side > out - .18f)
                sum.x += l.x, sum.y += l.y, sum.z += l.z, sum.size += l.size, sum.r += l.r, sum.g += l.g, sum.b += l.b, n++;
        if (n)
            two.push_back({ sum.x / n, sum.y / n, sum.z / n, sum.size / n, sum.r / n, sum.g / n, sum.b / n });
    }
    return two;
}

// How much of a headlight's light gets through the dirt on its glass. dirt: the car's own, as GT4 counts it, 0 washed to .8 (what it stops at): rain,
// snow, gravel and grass bring it. It takes the light away bit by bit, and from .6 on no more: 30 % is left, about what every beam was once
inline constexpr float kBeamLeast = .3f;
inline float ThroughDirt(float dirt) { return 1 - (1 - kBeamLeast) * std::clamp(dirt / .6f, 0.0f, 1.0f); }
}
