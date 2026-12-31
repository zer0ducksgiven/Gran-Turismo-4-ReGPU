#pragma once
// Rygar Edition's weather for the host: what the game shows now (told by src/game/runtime/rygar_weather.c) and the ground it
// falls on, for the picture (src/host/envlight.cpp) and the sound.
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/include/rygar_weather.h"
#include "hal/rygar/casters.h"
#include "hal/rygar/day_paint.h"
#include "hal/rygar/ground_map.h"
#include "hal/rygar/lamp_heads.h"
#include "hal/rygar/road_place.h"
#include "hal/rygar/roofs.h"
#include "hal/rygar/sunlight.h"

namespace hal::rygar
{
struct WeatherShown
{
    bool on = false, racing = false; // racing: a race or its replay, else a menu around it
    uint32_t ms = 0;
    RygarWeatherPlan plan{};
    std::shared_ptr<const RygarGround> ground; // way >= 5: what lies on the road
};
WeatherShown Weather(); // the game thread's
std::atomic<bool>& RunSky(); // a challenge run's race has weather, whether the mod is on or not
int WeatherOdds();      // the switch and "How often" in tenths, -1 off: in a championship those it began with
bool WeatherPossible(); // the renderer can draw it
bool InChampionship();  // a championship runs, with the rules it began with (src/hal/rygar/rygar.cpp)

// The course under it: the collision mesh and where each triangle of it lies
struct CourseGround
{
    uint32_t serial = 0; // another one: another number
    RoadPlaces places;
    std::vector<float> vertices;    // x, y, z each
    std::vector<uint32_t> indices;  // three a triangle
    GroundMap map;                  // its corners' places on the lap
    RoofMap roofs;                  // what it has overhead
    Casters casters;                // what throws shadows, and the ones GT4 has painted
    SunBlocks blocks;               // the same for a ray: who is in the sun
    CourseLights lights;            // beside the track, with their lamps
    DayPaint day;                   // what is painted as a night, by day
};
std::shared_ptr<const CourseGround> Ground();
// What is heard at the camera: once a picture of a race (the sound dies away when none comes)
void Storm(float rain, float wind, float roofed, float volume);
void Thunder(float metres);
}
