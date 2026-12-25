// Exercise the shader one axis at a time, including the wrap through zero.
#include <cmath>
#include <cstdio>

using std::floor;
using float2 = float;
#define precise
#include "host/renderer/bilinear.inl"
#undef precise

int main()
{
    // A single opaque texel between two transparent ones, sampled just
    // before the opaque one. The old pair extrapolated past full opacity.
    const auto edge = Bilinear(63.0f / 64);
    if (edge.base != 0 || edge.weight != 15.0f / 16)
    {
        std::fprintf(stderr, "cut-out edge: base %f, weight %f\n", edge.base, edge.weight);
        return 1;
    }

    for (int i = -4096; i <= 4096; ++i)
    {
        const float at = i / 1024.0f;
        const auto [base, weight] = Bilinear(at);
        // Each group of 64 positions is a sixteenth, with the last point
        // snapping to the next step. Offset into positive integers for /.
        const int expected = (i + 4096 + 1) / 64 - 64;
        if (weight < 0 || weight >= 1 || base != floor(base) ||
            base + weight != expected / 16.0f)
        {
            std::fprintf(stderr, "at %f: base %f, weight %f\n", at, base, weight);
            return 1;
        }
    }
}
