#pragma once
// What GT4's tables say about each car (read by src/hal/vspec_champ.cpp): the Championship Builder's rules and the big
// grids' rivals (src/hal/rivals.cpp) go by it.
#include <map>
#include <string>

namespace hal
{
struct CarFacts
{
    int year = 0, country = 0, maker = -1, drive = -1, asp = 0; // asp: 1 NA, 2 turbo, 3 supercharged
};
const std::map<std::string, CarFacts>& AllCarFacts(); // by GENERIC_CAR name; read the first time it is asked for
}
