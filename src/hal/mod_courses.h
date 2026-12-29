#pragma once
// New tracks (docs/MODS.md, "New tracks"): mods made for GT4 Revisited, courses/<label>.ini. mod_courses.cpp makes the
// game's own files from one: crs/<label>, crs/<label>.ad and the menus' pictures; mod_cars.cpp puts it in the tables and lists.

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "hal/mod_cars.h"
#include "hal/mod_mesh.h"

namespace mods
{
struct Course
{
    std::string label, name, text, base = "autumn"; // text: the menus' line about it. base: the disc's course it starts from
    std::filesystem::path root;                     // its mod's folder
    std::string own;                                // a course file of the mod that it starts from (under root), or empty
    std::vector<std::pair<std::string, std::string>> parts; // what is taken from elsewhere: a part's name, a course or a file
    std::string like, category;                     // whose wet settings; world, original, city or dirt
    std::string photo, map, logo, thumb;            // pictures of the mod
    std::string film;                               // MPEG-2, for Arcade's page of tracks (mod_cars.cpp, FilmFile)
    std::optional<bool> wet;
    std::optional<uint8_t> surface;
    int cars = 0;                                   // the most in a race (0: the base's)
    float length = 0, height = 0;                   // metres, for the menus
    bool hasBase = false;
};
// A course's text file; why it can't be used in error
std::optional<Course> ReadCourse(const std::filesystem::path& ini, std::string& error);

struct MadeCourse
{
    Bytes drivers;                      // crs/<label>.ad
    std::filesystem::path file;         // crs/<label>, kept in the cache: it can be over 100 MB
    uint64_t size = 0;
    std::vector<std::array<float, 2>> line; // the way round, for the map
    float lap = 0, climb = 0;           // metres
};
// logo: for the replay's title. most: the biggest the file may be
MadeCourse MakeCourse(const Course& c, const Bytes& logo, const Reader& read, const std::filesystem::path& cache, uint64_t most, std::string& error);
// A film of a mod's by the place gt4_mod_film gave it, or null; whether there is a mod's track
const std::filesystem::path* FilmFile(uint32_t sector);
bool AnyCourse();
// Whether its last 400 m, a rolling start's run-up, have a turn that a field two abreast at 80 km/h doesn't get round
bool SharpRunUp(const std::vector<std::array<float, 2>>& line);
// The way round, drawn w by h
Image DrawMap(const std::vector<std::array<float, 2>>& line, uint32_t w, uint32_t h);

// The made courses' files, for the disc's volume: { path there, the file }
const std::vector<std::pair<std::string, std::filesystem::path>>& CourseFiles();
void AddCourseFile(const std::string& path, const std::filesystem::path& file, uint64_t size);
}
