// How many of the menus' frames are drawn in one picture (hal/merge_most.h): report 156, a garage's car shown at 12 pictures a
// second on graphics that could draw it at 54, four frames in each.
#include "hal/merge_most.h"
#include <cstdio>

int main()
{
    using hal::MergeMost;
    int bad = 0;
    const auto check = [&](bool ok, const char* what) {
        if (!ok)
            bad++, std::printf("%s\n", what);
    };
    check(MergeMost(4, 0, 0) == 4 && MergeMost(4, 5, 0) == 4, "a GPU that keeps up no longer makes up for a late picture");
    check(MergeMost(4, 18, 0) == 1 && MergeMost(4, 80, 0) == 1, "frames are merged though the GPU is what is slow");
    check(MergeMost(4, 18, 60) == 1 && MergeMost(4, 18, 144) == 1, "the same with a cap of 60 and more");
    check(MergeMost(4, 5, 30) == 4 && MergeMost(4, 16, 30) == 2, "a cap of 30 slows the menus down");
    check(MergeMost(4, 24, 30) == 1, "a cap of 30 has more merged than the GPU draws in that time");
    check(MergeMost(1, 5, 0) == 1 && MergeMost(1, 16, 15) == 1, "more than the most");

    // the pictures of a menu whose frames take the GPU `cost`, each with the frames that came in while the last was drawn
    const auto shown = [](double cost, bool rule) {
        double ms = 0, time = 0, waiting = 1;
        int pictures = 0;
        for (; time < 5000; pictures++)
        {
            const unsigned most = rule ? MergeMost(4, ms, 0) : 4, frames = std::min(most, unsigned(waiting));
            const double took = std::max(cost * frames, 1000.0 / 60);
            ms = hal::FollowGpuMs(ms, cost * frames, frames), time += took;
            waiting = std::max(1.0, waiting - frames + took / (1000.0 / 60));
        }
        return pictures / 5;
    };
    check(shown(18, false) < 20, "(the model has no runaway without the rule)");
    check(shown(18, true) >= 50, "the garage's car at 18 ms a frame is not shown 50 times a second");
    check(shown(5, true) == shown(5, false), "a GPU that keeps up is held by the rule");
    std::printf("%s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
