#include "host/scratches.h"
#include <cassert>

int main()
{
    using namespace scratches;
    ScratchBounds bounds;
    const float box[] = {0, 0, 0, -1, 1, 1, 2, 1};
    const float rear[] = {-0.1f, -0.5f, 1.8f, 0.1f, -0.4f, 2};
    const float front[] = {-0.1f, -0.5f, -2, 0.1f, -0.4f, -1.8f};
    assert(!bounds.Touches(front, box));
    bounds.Add(3, 32, 6);
    assert(bounds.Touches(front, box));
    assert(!bounds.Touches(rear, box));
    // The sample can move 18 cm on an end, with another half texel of filtering.
    const float edge[] = {0.22f, -0.55f, -2, 0.23f, -0.54f, -2};
    assert(bounds.Touches(edge, box));
    const float roof[] = {-1, 0.8f, -2, 1, 1, 2};
    assert(!bounds.Touches(roof, box));
    bounds.Add(0, 0, 15);
    assert(bounds.Touches(roof, box)); // clamped last row and column zero
    assert(!bounds.Touches(rear, box));
    bounds.Add(2, 31, 6);
    assert(bounds.Touches(rear, box));

    // A right-side rub on a translated body in race mesh units. Check both
    // extremes of the shader's 30 cm displacement and the opposite panel.
    const float race[] = {100, 200, 300, -1, 4096, 4096, 8192, 1.0f / 4096};
    bounds = {};
    bounds.Add(1, 32, 0);
    for (float z : {-0.33f, 0.26f})
    {
        const float at = 300 + z * 4096;
        float panel[] = {4196, -3900, at, 4196, -3900, at};
        assert(bounds.Touches(panel, race));
        panel[0] = panel[3] = -3996;
        assert(!bounds.Touches(panel, race));
    }
}
