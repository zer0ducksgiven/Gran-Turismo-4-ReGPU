// How long a target that was read by its place in the GS's memory keeps whole samples a GS pixel (renderer/whole_grid.h): in a race no
// longer than a cut's fade can pause, as its scene is drawn with 2.5 times the pixels for as long; in the menus 600 pictures.
#include "host/renderer/whole_grid.h"
#include <cstdio>

int main()
{
    using whole_grid::Lasts;
    int bad = 0;
    const auto check = [&](bool ok, const char* what) {
        if (!ok)
            bad++, std::printf("%s\n", what);
    };
    check(!Lasts(5000, 0, true) && !Lasts(5000, 0, false), "a target nothing has read so has it");
    check(Lasts(5000, 5000, true) && Lasts(5000, 5000, false), "the picture that reads it has not");
    check(Lasts(5010, 5000, true), "a fade that reads it now and then changes its grid to and fro");
    check(!Lasts(5100, 5000, true), "a race's scene still has it 100 pictures after its start");
    check(Lasts(5100, 5000, false) && Lasts(5599, 5000, false) && !Lasts(5600, 5000, false), "the menus' while is not 600 pictures");
    check(Lasts(5000 + whole_grid::kRace + 1, 5000, true, 2) && !Lasts(5000 + whole_grid::kRace + 2, 5000, true, 2), "the pictures more are not counted");
    std::printf("%s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
