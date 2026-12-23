#pragma once
// The courses' photos behind the Championship Builder's Custom Events page (docs/CHAMPIONSHIP-BUILDER.md): one PNG a
// course in the courses folder beside the program, taken in this game. They are made into the game's own pictures as it
// starts, and served as files of the disc's.
#include <cstdint>
#include <string>
#include <vector>

namespace hal
{
struct CoursePhoto
{
    std::string path; // as the game asks for it
    std::vector<uint8_t> bytes;
};
const std::vector<CoursePhoto>& CoursePhotos(); // read at the first call
std::string CoursePhotoPath(std::string course); // "" when it has none; a reversed course has its forward one's
std::string CourseMapPath(std::string course);   // the disc's own map of it, likewise
}
