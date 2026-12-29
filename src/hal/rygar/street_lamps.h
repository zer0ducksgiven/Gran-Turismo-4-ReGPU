#pragma once
// Street lamps that the author's list of lights (light_data.h) leaves out: a mast with a head at each end of its two arms, the same model
// beside Tsukuba's back straight and at the old Fuji. Their places are those of the masts in the courses' own models.
#include <cstdint>

#include "hal/rygar/light_data.h"

namespace hal::rygar
{
struct StreetLamp // between its two heads; from there to one of them
{
    float x, y, z, armX, armZ;
};
struct StreetLamps // a layout, as TrackLights has it
{
    uint32_t course;
    int first, count;
};
inline constexpr StreetLamp kStreetLamps[] = {
    // Tsukuba
    { -56.27f, 19.40f, 87.40f, -.97f, 2.07f },
    { -21.71f, 19.27f, 103.79f, -.97f, 2.07f },
    { 14.26f, 19.27f, 119.12f, -.97f, 2.07f },
    { 51.92f, 19.27f, 135.43f, -.97f, 2.07f },
    { 86.60f, 19.21f, 148.98f, -.97f, 2.07f },
    // Fuji Speedway of the '80s and '90s
    { -269.0f, 27.13f, -105.6f, 2.18f, 0 },
    { -229.0f, 27.13f, -105.6f, 0, 2.18f },
    { -189.0f, 27.13f, -105.6f, 2.18f, 0 },
    { -149.0f, 27.13f, -105.6f, 0, 2.18f },
    { -109.0f, 27.13f, -105.6f, 0, 2.18f },
    { -69.0f, 27.13f, -105.6f, 0, 2.18f },
    { -29.0f, 27.13f, -105.6f, 0, 2.18f },
};
inline constexpr StreetLamps kStreetLampsOf[] = {
    { 0x9DABF0C7u, 0, 5 }, // tsukuba
    { 0x07E43C42u, 0, 5 }, // tsukuba_wet
    { 0x1EDF87BBu, 5, 7 }, // fisco
    { 0x71C5591Eu, 5, 7 }, // fisco_old
    { 0x476A9E2Du, 5, 7 }, // fisco_slalom
};
// each(TrackLight) for every light beside this layout
template <class Each> void LightsBeside(uint32_t course, Each&& each)
{
    for (const TrackLights& t : kTrackLights)
        if (t.course == course)
        {
            for (int i = t.first; i < t.first + t.count; i++)
                each(kLights[i]);
            break;
        }
    for (const StreetLamps& t : kStreetLampsOf)
        if (t.course == course)
            for (int i = t.first; i < t.first + t.count; i++)
                for (const float side : { 1.0f, -1.0f })
                {
                    const StreetLamp& s = kStreetLamps[i];
                    each(TrackLight{ s.x + s.armX * side, s.y, s.z + s.armZ * side, 0xFFD9A0, 1.0f, 30.0f, 0.0f, -90.0f, 70.0f, 1110, 360 });
                }
}
}
